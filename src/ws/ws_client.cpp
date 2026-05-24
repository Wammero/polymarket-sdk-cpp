#include <polymarket/ws/ws_client.hpp>
#include <glaze/glaze.hpp>

extern "C" {
#include <libusockets.h>
}

#include <openssl/rand.h>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <arpa/inet.h>

#ifdef __linux__
#include <endian.h>
#elif defined(__APPLE__)
#include <libkern/OSByteOrder.h>
#define be64toh(x) OSSwapBigToHostInt64(x)
#define htobe64(x) OSSwapHostToBigInt64(x)
#endif

namespace polymarket {

// ============================================================
// Subscription JSON (matches Rust SDK protocol)
// ============================================================

namespace detail_ws {

struct MarketSubscribeMsg {
    std::string type = "market";
    std::string operation = "subscribe";
    std::vector<std::string> assets_ids;
    bool initial_dump = true;
    // Optional so V1 servers see the legacy subscribe shape (Glaze omits nullopt).
    std::optional<bool> custom_feature_enabled;
};

struct MarketUnsubscribeMsg {
    std::string type = "market";
    std::string operation = "unsubscribe";
    std::vector<std::string> assets_ids;
};

struct UserAuthBlock {
    std::string apiKey;
    std::string secret;
    std::string passphrase;
};

struct UserSubscribeMsg {
    std::string type = "user";
    std::string operation = "subscribe";
    UserAuthBlock auth;
    std::vector<std::string> markets;
    std::vector<std::string> assets_ids;
    bool initial_dump = true;
    std::optional<bool> custom_feature_enabled;
};

} // namespace detail_ws
using namespace detail_ws;

namespace {

// ============================================================
// Fast PRNG for WS mask key (xorshift32, ~2ns vs RAND_bytes ~200ns)
// RFC 6455 requires unpredictable mask but NOT crypto-strength
// ============================================================

struct Xorshift32 {
    uint32_t state;
    Xorshift32() {
        RAND_bytes(reinterpret_cast<unsigned char*>(&state), 4);
        if (state == 0) state = 1; // xorshift degenerates at zero
    }
    uint32_t operator()() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
};
thread_local Xorshift32 g_mask_rng;

// ============================================================
// URL parser
// ============================================================

struct ParsedUrl {
    std::string host;
    int port = 443;
    std::string path = "/";
    bool ssl = true;
};

ParsedUrl parse_ws_url(const std::string& url) {
    ParsedUrl r;
    size_t pos = 0;
    if (url.starts_with("wss://")) { r.ssl = true; r.port = 443; pos = 6; }
    else if (url.starts_with("ws://")) { r.ssl = false; r.port = 80; pos = 5; }

    auto slash = url.find('/', pos);
    if (slash != std::string::npos) {
        r.host = url.substr(pos, slash - pos);
        r.path = url.substr(slash);
    } else {
        r.host = url.substr(pos);
    }

    auto colon = r.host.find(':');
    if (colon != std::string::npos) {
        r.port = std::stoi(r.host.substr(colon + 1));
        r.host = r.host.substr(0, colon);
    }
    return r;
}

// ============================================================
// Base64 (via OpenSSL)
// ============================================================

std::string base64_encode(const unsigned char* data, size_t len) {
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO* mem = BIO_new(BIO_s_mem());
    b64 = BIO_push(b64, mem);
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    BIO_write(b64, data, static_cast<int>(len));
    (void)BIO_flush(b64);
    BUF_MEM* bptr;
    BIO_get_mem_ptr(b64, &bptr);
    std::string result(bptr->data, bptr->length);
    BIO_free_all(b64);
    return result;
}

// ============================================================
// WS frame writer (client→server, MUST mask per RFC 6455)
// ============================================================

std::string ws_write_frame(std::string_view payload, uint8_t opcode, bool fin = true) {
    std::string frame;
    frame.reserve(14 + payload.size());

    frame.push_back(static_cast<char>((fin ? 0x80 : 0) | opcode));

    if (payload.size() < 126) {
        frame.push_back(static_cast<char>(0x80 | payload.size()));
    } else if (payload.size() <= 0xFFFF) {
        frame.push_back(static_cast<char>(0x80 | 126));
        uint16_t len = htons(static_cast<uint16_t>(payload.size()));
        frame.append(reinterpret_cast<char*>(&len), 2);
    } else {
        frame.push_back(static_cast<char>(0x80 | 127));
        uint64_t len = htobe64(payload.size());
        frame.append(reinterpret_cast<char*>(&len), 8);
    }

    // Fast mask (xorshift32 instead of RAND_bytes)
    uint32_t mask_key = g_mask_rng();
    char mask[4];
    memcpy(mask, &mask_key, 4);
    frame.append(mask, 4);

    size_t off = frame.size();
    frame.append(payload);
    // Mask 4 bytes at a time (like tungstenite), then tail
    char* dst = frame.data() + off;
    size_t full = payload.size() & ~size_t(3);
    for (size_t i = 0; i < full; i += 4) {
        uint32_t chunk;
        memcpy(&chunk, dst + i, 4);
        chunk ^= mask_key;
        memcpy(dst + i, &chunk, 4);
    }
    for (size_t i = full; i < payload.size(); i++)
        dst[i] ^= mask[i & 3];

    return frame;
}

std::string ws_text_frame(std::string_view text)  { return ws_write_frame(text, 0x1); }
std::string ws_ping_frame()                        { return ws_write_frame({}, 0x9); }
std::string ws_pong_frame(std::string_view data)   { return ws_write_frame(data, 0xA); }
std::string ws_close_frame(uint16_t code = 1000) {
    char payload[2];
    uint16_t be = htons(code);
    memcpy(payload, &be, 2);
    return ws_write_frame({payload, 2}, 0x8);
}

// ============================================================
// WS frame parser — cursor-based, O(1) per frame (no memmove)
// Server→client frames are NOT masked (RFC 6455 §5.1)
// ============================================================

static constexpr size_t MAX_PAYLOAD_LENGTH = 16 * 1024 * 1024; // 16MB

struct WsFrameEvent {
    uint8_t opcode;
    std::string_view payload; // valid only during callback (points into buf_)
};

class FrameParser {
    std::string buf_;
    size_t offset_ = 0;
    std::string msg_accum_; // fragmented messages only
    uint8_t cont_opcode_ = 0;
    bool error_ = false;

public:
    template<typename Cb>
    void feed(const char* data, int len, Cb&& on_frame) {
        buf_.append(data, static_cast<size_t>(len));

        while (!error_) {
            size_t avail = buf_.size() - offset_;
            if (avail < 2) break;

            const char* p = buf_.data() + offset_;
            uint8_t b0 = static_cast<uint8_t>(p[0]);
            uint8_t b1 = static_cast<uint8_t>(p[1]);

            bool fin       = b0 & 0x80;
            uint8_t opcode = b0 & 0x0F;
            uint64_t plen  = b1 & 0x7F;
            size_t hdr     = 2;

            if (plen == 126) {
                if (avail < 4) break;
                uint16_t tmp;
                memcpy(&tmp, p + 2, 2);
                plen = ntohs(tmp);
                hdr = 4;
            } else if (plen == 127) {
                if (avail < 10) break;
                uint64_t tmp;
                memcpy(&tmp, p + 2, 8);
                plen = be64toh(tmp);
                hdr = 10;
            }

            // Frame size limit (prevent OOM from corrupted length)
            if (plen > MAX_PAYLOAD_LENGTH) {
                error_ = true;
                break;
            }

            size_t total = hdr + static_cast<size_t>(plen);
            if (avail < total) break;

            std::string_view payload(p + hdr, static_cast<size_t>(plen));

            if (opcode == 0) { // CONTINUATION
                msg_accum_.append(payload);
                if (fin) {
                    on_frame(WsFrameEvent{cont_opcode_,
                             std::string_view(msg_accum_)});
                    msg_accum_.clear();
                    cont_opcode_ = 0;
                }
            } else if (opcode >= 0x8) {
                // Control frames — never fragmented, always complete
                on_frame(WsFrameEvent{opcode, payload});
            } else {
                // TEXT or BINARY
                if (fin) {
                    on_frame(WsFrameEvent{opcode, payload});
                } else {
                    cont_opcode_ = opcode;
                    msg_accum_.assign(payload);
                }
            }

            offset_ += total;
        }

        // Compact buffer when cursor passes half (amortized O(1))
        if (offset_ > buf_.size() / 2 && offset_ > 0) {
            buf_.erase(0, offset_);
            offset_ = 0;
        }
    }

    void reset() {
        buf_.clear();
        offset_ = 0;
        msg_accum_.clear();
        cont_opcode_ = 0;
        error_ = false;
    }
};

// ============================================================
// HTTP upgrade handshake with Sec-WebSocket-Accept verification
// ============================================================

std::string generate_ws_key() {
    unsigned char bytes[16];
    RAND_bytes(bytes, 16);
    return base64_encode(bytes, 16);
}

std::string make_upgrade_request(const std::string& host, const std::string& path,
                                  const std::string& key) {
    return "GET " + path + " HTTP/1.1\r\n"
           "Host: " + host + "\r\n"
           "Upgrade: websocket\r\n"
           "Connection: Upgrade\r\n"
           "Sec-WebSocket-Key: " + key + "\r\n"
           "Sec-WebSocket-Version: 13\r\n"
           "\r\n";
}

bool verify_upgrade_response(const std::string& response, const std::string& ws_key) {
    if (response.find("HTTP/1.1 101") == std::string::npos)
        return false;

    // RFC 6455 §4.2.2: Sec-WebSocket-Accept = base64(SHA1(key + magic))
    static constexpr const char* ws_magic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string accept_input = ws_key + ws_magic;

    unsigned char sha1_hash[EVP_MAX_MD_SIZE];
    unsigned int sha1_len = 0;
    if (!EVP_Digest(accept_input.data(), accept_input.size(),
                    sha1_hash, &sha1_len, EVP_sha1(), nullptr))
        return false; // crypto failure — reject handshake
    std::string expected = base64_encode(sha1_hash, sha1_len);

    // Find Sec-WebSocket-Accept header
    auto pos = response.find("Sec-WebSocket-Accept: ");
    if (pos == std::string::npos)
        pos = response.find("sec-websocket-accept: ");
    if (pos == std::string::npos) return false;

    pos += 22;
    auto end = response.find("\r\n", pos);
    if (end == std::string::npos) return false;

    std::string_view actual(response.data() + pos, end - pos);
    while (!actual.empty() && actual.back() == ' ')
        actual.remove_suffix(1);

    return actual == expected;
}

} // anonymous namespace

// ============================================================
// WsClient::Impl — custom WS on uSockets (epoll + TLS)
// ============================================================

struct WsClient::Impl {
    Config config;
    ParsedUrl url;
    int ssl_flag = 0; // 0 or 1, set from url.ssl

    // Level 2+3 callbacks
    OnMessage    on_msg;
    OnRawMessage on_raw;
    OnConnect    on_conn;
    OnDisconnect on_disc;
    OnError      on_err;

    // Level 1: typed callbacks (skip variant, zero overhead)
    std::function<void(WsBookUpdate)>      on_book;
    std::function<void(WsPriceChange)>     on_price;
    std::function<void(WsLastTradePrice)>  on_trade;
    std::function<void(WsTickSizeChange)>  on_tick_size;
    std::function<void(WsBestBidAsk)>      on_bba;
    std::function<void(WsNewMarket)>       on_new_mkt;
    std::function<void(WsMarketResolved)>  on_mkt_resolved;
    std::function<void(WsTradeMessage)>    on_user_trade;
    std::function<void(WsOrderMessage)>    on_user_order;

    // Subscription state
    std::mutex sub_mutex;
    std::vector<std::string> market_assets;
    struct UserAuth {
        std::string api_key, secret, passphrase;
        std::vector<std::string> market_ids, asset_ids;
    };
    std::optional<UserAuth> user_auth;

    // uSockets state
    us_loop_t* loop = nullptr;
    us_socket_context_t* ctx = nullptr;
    us_socket_t* socket = nullptr;
    us_timer_t* ping_timer = nullptr;
    us_timer_t* reconnect_timer = nullptr;

    // Thread
    std::thread loop_thread;
    std::atomic<bool> is_connected{false};
    std::atomic<bool> running{false};
    std::atomic<bool> should_stop{false};

    // Send queue (user thread → event loop via us_wakeup_loop)
    std::mutex send_mutex;
    std::vector<std::string> send_queue;
    std::vector<std::string> send_drain_; // reused in flush, no alloc per wakeup

    // WS protocol state
    enum class Phase { HTTP_UPGRADE, WS_FRAMES };
    Phase phase = Phase::HTTP_UPGRADE;
    std::string http_buf;
    FrameParser frame_parser;
    std::string ws_key;
    std::string pending_write;

    // Close frame state
    uint16_t ws_close_code_ = 1006;
    std::string ws_close_reason_;

    // PONG tracking (Rust SDK: heartbeat_timeout = 15s)
    std::atomic<bool> pong_received{false};

    // Reconnect state
    int reconnect_attempt = 0;

    // Old context for deferred cleanup
    us_socket_context_t* old_ctx_ = nullptr;
    int old_ssl_ = 0;

    explicit Impl(Config cfg) : config(std::move(cfg)) {
        url = parse_ws_url(config.url);
        ssl_flag = url.ssl ? 1 : 0;
    }

    ~Impl() { stop(); }

    // --- Event loop thread ---

    void start() {
        if (running.exchange(true)) return;
        should_stop = false;
        loop_thread = std::thread([this]() { run_loop(); });
    }

    void stop() {
        // exchange ensures only one thread enters the shutdown path
        if (!running.exchange(false)) return;
        should_stop = true;
        if (loop) us_wakeup_loop(loop);
        if (loop_thread.joinable()) {
            if (loop_thread.get_id() != std::this_thread::get_id()) {
                // Normal case: called from user thread — join synchronously
                loop_thread.join();
            } else {
                // Called from I/O thread (e.g., callback-triggered destructor).
                // Cannot join self — detach and let thread exit naturally.
                // WARNING: caller must ensure WsClient outlives the I/O thread.
                // Do NOT destroy WsClient from within a callback.
                loop_thread.detach();
            }
        }
    }

    void run_loop() {
        loop = us_create_loop(nullptr,
            [](us_loop_t* l) { // wakeup_cb
                auto* self = *static_cast<Impl**>(us_loop_ext(l));
                if (self->should_stop) {
                    if (self->ping_timer) { us_timer_close(self->ping_timer); self->ping_timer = nullptr; }
                    if (self->reconnect_timer) { us_timer_close(self->reconnect_timer); self->reconnect_timer = nullptr; }
                    if (self->socket) {
                        us_socket_close(self->ssl_flag, self->socket, 0, nullptr);
                        self->socket = nullptr;
                    }
                    if (self->ctx) {
                        us_socket_context_close(self->ssl_flag, self->ctx);
                    }
                    return;
                }
                self->flush_send_queue();
            },
            [](us_loop_t*) {}, // pre_cb
            [](us_loop_t*) {}, // post_cb
            sizeof(Impl*));

        *static_cast<Impl**>(us_loop_ext(loop)) = this;
        initiate_connect();
        us_loop_run(loop);

        // Free any pending old context from schedule_reconnect
        if (old_ctx_) { us_socket_context_free(old_ssl_, old_ctx_); old_ctx_ = nullptr; }
        if (ctx) { us_socket_context_free(ssl_flag, ctx); ctx = nullptr; }
        us_loop_free(loop);
        loop = nullptr;
    }

    void initiate_connect() {
        us_socket_context_options_t opts = {};
        ctx = us_create_socket_context(ssl_flag, loop, sizeof(Impl*), opts);
        if (!ctx) {
            if (on_err) on_err("Failed to create socket context");
            return;
        }

        // TLS 1.2+ for Cloudflare; set default CAs; skip peer verification (SDK client)
        if (ssl_flag) {
            auto* ssl_ctx = static_cast<SSL_CTX*>(
                us_socket_context_get_native_handle(1, ctx));
            if (ssl_ctx) {
                SSL_CTX_set_min_proto_version(ssl_ctx, TLS1_2_VERSION);
                SSL_CTX_set_default_verify_paths(ssl_ctx);
                SSL_CTX_set_verify(ssl_ctx, SSL_VERIFY_PEER, nullptr);
            }
        }

        *static_cast<Impl**>(us_socket_context_ext(ssl_flag, ctx)) = this;
        register_callbacks();

        phase = Phase::HTTP_UPGRADE;
        http_buf.clear();
        frame_parser.reset();
        ws_key = generate_ws_key();
        ws_close_code_ = 1006;
        ws_close_reason_.clear();

        socket = us_socket_context_connect(ssl_flag, ctx, url.host.c_str(), url.port,
                                            nullptr, 0, sizeof(Impl*));
    }

    // Helper: retrieve Impl* from socket via context ext.
    // ssl_flag is stored in Impl, but callback lambdas can't capture it.
    // Solution: store Impl* in socket ext (allocated via socket_ext_size in connect).
    // But uSockets stores ext per-context, not per-socket for context callbacks.
    // We use ssl_flag from the context we registered with — it's always correct
    // because we pass ssl to register_callbacks and all callbacks are on THAT context.
    void register_callbacks() {
        // We need ssl_flag inside lambdas but can't capture. uSockets context_ext
        // stores our Impl* which has ssl_flag. The trick: we always register with
        // the correct ssl value, so us_socket_context(ssl, s) works.
        // We template-instantiate for ssl=0 and ssl=1 to avoid runtime dispatch.
        if (ssl_flag)
            register_callbacks_impl<1>();
        else
            register_callbacks_impl<0>();
    }

    template<int SSL>
    void register_callbacks_impl() {
        us_socket_context_on_open(SSL, ctx, [](us_socket_t* s, int /*is_client*/, char*, int) -> us_socket_t* {
            auto* self = *static_cast<Impl**>(us_socket_context_ext(SSL, us_socket_context(SSL, s)));
            self->on_socket_open(s);
            return s;
        });

        us_socket_context_on_data(SSL, ctx, [](us_socket_t* s, char* data, int len) -> us_socket_t* {
            auto* self = *static_cast<Impl**>(us_socket_context_ext(SSL, us_socket_context(SSL, s)));
            self->on_socket_data(data, len);
            return s;
        });

        us_socket_context_on_close(SSL, ctx, [](us_socket_t* s, int code, void*) -> us_socket_t* {
            auto* self = *static_cast<Impl**>(us_socket_context_ext(SSL, us_socket_context(SSL, s)));
            self->on_socket_close(code);
            return s;
        });

        us_socket_context_on_connect_error(SSL, ctx, [](us_socket_t* s, int code) -> us_socket_t* {
            auto* self = *static_cast<Impl**>(us_socket_context_ext(SSL, us_socket_context(SSL, s)));
            self->on_connect_error(code);
            return s;
        });

        us_socket_context_on_end(SSL, ctx, [](us_socket_t* s) -> us_socket_t* {
            us_socket_close(SSL, s, 0, nullptr);
            return s;
        });

        us_socket_context_on_writable(SSL, ctx, [](us_socket_t* s) -> us_socket_t* {
            auto* self = *static_cast<Impl**>(us_socket_context_ext(SSL, us_socket_context(SSL, s)));
            if (!self->pending_write.empty()) {
                int written = us_socket_write(SSL, s,
                    self->pending_write.data(),
                    static_cast<int>(self->pending_write.size()), 0);
                if (written > 0)
                    self->pending_write.erase(0, static_cast<size_t>(written));
            }
            return s;
        });

        us_socket_context_on_timeout(SSL, ctx, [](us_socket_t* s) -> us_socket_t* { return s; });
        us_socket_context_on_long_timeout(SSL, ctx, [](us_socket_t* s) -> us_socket_t* { return s; });
    }

    // --- Socket callbacks ---

    void on_socket_open(us_socket_t* s) {
        socket = s;
        reconnect_attempt = 0;

        // SNI for TLS (uSockets v0.8.8 doesn't set it for client connections)
        if (ssl_flag) {
            auto* ssl_obj = static_cast<SSL*>(us_socket_get_native_handle(1, s));
            if (ssl_obj) {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
                SSL_set_tlsext_host_name(ssl_obj, url.host.c_str());
#pragma GCC diagnostic pop
            }
        }

        auto req = make_upgrade_request(url.host, url.path, ws_key);
        int written = us_socket_write(ssl_flag, s, req.data(), static_cast<int>(req.size()), 0);
        if (written < static_cast<int>(req.size()))
            pending_write = req.substr(static_cast<size_t>(std::max(written, 0)));
    }

    void on_socket_data(char* data, int len) {
        if (phase == Phase::HTTP_UPGRADE) {
            http_buf.append(data, static_cast<size_t>(len));
            auto end = http_buf.find("\r\n\r\n");
            if (end == std::string::npos) return;

            if (!verify_upgrade_response(http_buf, ws_key)) {
                if (on_err) on_err("WS upgrade failed: " + http_buf.substr(0, 80));
                us_socket_close(ssl_flag, socket, 0, nullptr);
                return;
            }

            phase = Phase::WS_FRAMES;
            is_connected.store(true, std::memory_order_release);
            start_ping_timer();
            resubscribe();
            if (on_conn) on_conn();

            size_t ws_start = end + 4;
            if (ws_start < http_buf.size())
                process_ws_data(http_buf.data() + ws_start,
                                static_cast<int>(http_buf.size() - ws_start));
            http_buf.clear();
            http_buf.shrink_to_fit();
        } else {
            process_ws_data(data, len);
        }
    }

    void process_ws_data(const char* data, int len) {
        frame_parser.feed(data, len, [this](WsFrameEvent ev) {
            switch (ev.opcode) {
                case 0x1: // TEXT
                case 0x2: // BINARY
                    parse_and_deliver(ev.payload);
                    // on_raw after parse — avoids copy if unused (common case)
                    if (on_raw) on_raw(std::string(ev.payload));
                    break;
                case 0x8: { // CLOSE — parse code per RFC 6455 §5.5.1
                    uint16_t code = 1005; // No Status Rcvd
                    std::string reason;
                    if (ev.payload.size() >= 2) {
                        uint16_t raw;
                        memcpy(&raw, ev.payload.data(), 2);
                        code = ntohs(raw);
                        if (ev.payload.size() > 2)
                            reason.assign(ev.payload.data() + 2, ev.payload.size() - 2);
                    }
                    ws_close_code_ = code;
                    ws_close_reason_ = std::move(reason);
                    send_ws_frame(ws_close_frame(code));
                    break;
                }
                case 0x9: // PING
                    send_ws_frame(ws_pong_frame(ev.payload));
                    break;
                case 0xA: // PONG
                    pong_received.store(true, std::memory_order_release);
                    break;
            }
        });
    }

    void on_socket_close(int /*code*/) {
        socket = nullptr;
        bool was_connected = is_connected.exchange(false, std::memory_order_acq_rel);
        if (ping_timer) { us_timer_close(ping_timer); ping_timer = nullptr; }

        if (was_connected && on_disc)
            on_disc(ws_close_code_,
                    ws_close_reason_.empty() ? "Connection closed" : ws_close_reason_);

        ws_close_code_ = 1006;
        ws_close_reason_.clear();

        if (config.auto_reconnect && !should_stop)
            schedule_reconnect();
    }

    void on_connect_error(int code) {
        socket = nullptr;
        if (on_err) on_err("Connect failed: code=" + std::to_string(code));
        if (config.auto_reconnect && !should_stop)
            schedule_reconnect();
    }

    // --- Ping timer ---

    // Ping/pong heartbeat with timeout detection (matches Rust SDK)
    // Every ping_interval: send PING, check if previous PONG arrived.
    // If no PONG within pong_timeout: close connection (triggers reconnect).
    int pong_miss_count_ = 0;

    void start_ping_timer() {
        pong_received.store(true, std::memory_order_release); // first cycle is free
        pong_miss_count_ = 0;
        ping_timer = us_create_timer(loop, 0, sizeof(Impl*));
        *static_cast<Impl**>(us_timer_ext(ping_timer)) = this;
        us_timer_set(ping_timer, [](us_timer_t* t) {
            auto* self = *static_cast<Impl**>(us_timer_ext(t));
            if (!self->socket || !self->is_connected.load(std::memory_order_acquire))
                return;

            // Check PONG from previous ping
            if (!self->pong_received.exchange(false, std::memory_order_acq_rel)) {
                ++self->pong_miss_count_;
                int max_misses = self->config.pong_timeout_sec / std::max(self->config.ping_interval_sec, 1);
                if (self->pong_miss_count_ >= max_misses) {
                    // Dead connection — close and trigger reconnect
                    if (self->on_err) self->on_err("PONG timeout");
                    us_socket_close(self->ssl_flag, self->socket, 0, nullptr);
                    return;
                }
            } else {
                self->pong_miss_count_ = 0;
            }

            self->send_ws_frame(ws_ping_frame());
        }, config.ping_interval_sec * 1000, config.ping_interval_sec * 1000);
    }

    // --- Reconnect (deferred ctx free — avoids use-after-free) ---

    void schedule_reconnect() {
        // Max attempts check (Rust SDK: configurable, default unlimited)
        if (config.max_reconnect_attempts > 0 && reconnect_attempt >= config.max_reconnect_attempts) {
            if (on_err) on_err("Max reconnect attempts (" + std::to_string(config.max_reconnect_attempts) + ") exceeded");
            return;
        }

        // Use unsigned arithmetic to avoid signed overflow UB
        unsigned shift = static_cast<unsigned>(1u << std::min(reconnect_attempt, 10));
        int wait_ms = std::min(
            static_cast<int>(std::min(static_cast<unsigned>(config.min_reconnect_wait_ms) * shift,
                                      static_cast<unsigned>(config.max_reconnect_wait_ms))),
            config.max_reconnect_wait_ms);
        ++reconnect_attempt;

        // Defer old ctx free: store in member, free at start of initiate_connect
        // (NOT here — we may still be inside a callback on this ctx)
        old_ctx_ = ctx;
        old_ssl_ = ssl_flag;
        ctx = nullptr;

        reconnect_timer = us_create_timer(loop, 0, sizeof(Impl*));
        *static_cast<Impl**>(us_timer_ext(reconnect_timer)) = this;
        us_timer_set(reconnect_timer, [](us_timer_t* t) {
            auto* self = *static_cast<Impl**>(us_timer_ext(t));
            us_timer_close(t);
            self->reconnect_timer = nullptr;
            // NOW safe to free old ctx (timer callback runs in next loop iteration)
            if (self->old_ctx_) {
                us_socket_context_free(self->old_ssl_, self->old_ctx_);
                self->old_ctx_ = nullptr;
            }
            if (!self->should_stop)
                self->initiate_connect();
        }, wait_ms, 0);
    }

    // --- Send ---

    void send_ws_frame(const std::string& frame) {
        if (socket && is_connected.load(std::memory_order_acquire))
            us_socket_write(ssl_flag, socket, frame.data(),
                            static_cast<int>(frame.size()), 0);
    }

    void enqueue_send(std::string msg) {
        { std::lock_guard lock(send_mutex); send_queue.push_back(std::move(msg)); }
        if (loop) us_wakeup_loop(loop);
    }

    void flush_send_queue() {
        { std::lock_guard lock(send_mutex); send_drain_.swap(send_queue); }
        for (auto& m : send_drain_)
            send_ws_frame(ws_text_frame(m));
        send_drain_.clear(); // keeps allocation for next flush
    }

    // --- Subscriptions ---

    void resubscribe() {
        std::lock_guard lock(sub_mutex);
        const std::optional<bool> cfe = config.custom_feature_enabled
            ? std::optional<bool>{true} : std::nullopt;
        if (!market_assets.empty()) {
            MarketSubscribeMsg sub;
            sub.assets_ids = market_assets;
            sub.custom_feature_enabled = cfe;
            std::string json;
            (void)glz::write_json(sub, json);
            send_ws_frame(ws_text_frame(json));
        }
        if (user_auth) {
            UserSubscribeMsg sub;
            sub.auth = {user_auth->api_key, user_auth->secret, user_auth->passphrase};
            sub.markets = user_auth->market_ids;
            sub.assets_ids = user_auth->asset_ids;
            sub.custom_feature_enabled = cfe;
            std::string json;
            (void)glz::write_json(sub, json);
            send_ws_frame(ws_text_frame(json));
        }
    }

    // --- JSON parsing (Glaze direct dispatch) ---
    //
    // Benchmarked: Glaze matches simdjson on-demand for these message sizes
    // (price_change ~400ns, book ~580ns, trade ~178ns). Glaze is faster for
    // array-heavy types (book) due to batch vector deserialization.
    // Keeping Glaze for all types: simpler, fewer deps, equally fast.

    static constexpr auto parse_opts = glz::opts{
        .error_on_unknown_keys = false
    };

    // Reusable parse buffer — avoids malloc per message
    std::string parse_buf_;

    // Fast event_type extraction: scan for "event_type":"xxx" without full parse.
    static std::string_view extract_event_type(std::string_view json) {
        constexpr std::string_view needle = "\"event_type\":\"";
        auto pos = json.find(needle);
        if (pos == std::string_view::npos) return {};
        pos += needle.size();
        auto end = json.find('"', pos);
        if (end == std::string_view::npos) return {};
        return json.substr(pos, end - pos);
    }

    // Direct dispatch: parse into concrete struct, call typed lambda OR generic callback.
    // Typed lambdas skip std::variant entirely — zero overhead.
    void dispatch_direct(std::string_view event_type, std::string& buf) {
        #define DISPATCH(et_str, Type, typed_cb) \
            if (event_type == et_str) { \
                Type m; \
                if (glz::read<parse_opts>(m, buf)) return; \
                if (typed_cb) { \
                    if (on_msg) { typed_cb(m); on_msg(WsMessage{std::move(m)}); } \
                    else { typed_cb(std::move(m)); } \
                } else if (on_msg) { on_msg(WsMessage{std::move(m)}); } \
                return; \
            }

        DISPATCH("book",             WsBookUpdate,      on_book)
        DISPATCH("price_change",     WsPriceChange,     on_price)
        DISPATCH("last_trade_price", WsLastTradePrice,  on_trade)
        DISPATCH("tick_size_change", WsTickSizeChange,  on_tick_size)
        DISPATCH("best_bid_ask",     WsBestBidAsk,      on_bba)
        DISPATCH("new_market",       WsNewMarket,       on_new_mkt)
        DISPATCH("market_resolved",  WsMarketResolved,  on_mkt_resolved)
        DISPATCH("trade",            WsTradeMessage,    on_user_trade)
        DISPATCH("order",            WsOrderMessage,    on_user_order)

        #undef DISPATCH
    }

    void parse_and_deliver(std::string_view json) {
        if (json.empty()) return;
        if (!on_msg && !on_book && !on_price && !on_trade && !on_raw) {
            if (!on_tick_size && !on_bba && !on_new_mkt &&
                !on_mkt_resolved && !on_user_trade && !on_user_order) return;
        }

        if (json.front() == '[') {
            // Array (initial dump): split then dispatch each element
            parse_buf_.assign(json.data(), json.size());
            std::vector<glz::raw_json> raw_events;
            if (glz::read_json(raw_events, parse_buf_)) return;
            for (auto& raw : raw_events) {
                auto et = extract_event_type(raw.str);
                if (!et.empty()) {
                    std::string elem(raw.str);
                    dispatch_direct(et, elem);
                }
            }
        } else if (json.front() == '{') {
            // Single object (hot path): reuse buffer, zero malloc after warmup
            auto et = extract_event_type(json);
            if (!et.empty()) {
                parse_buf_.assign(json.data(), json.size());
                dispatch_direct(et, parse_buf_);
            }
        }
    }
};

// ============================================================
// WsClient public API
// ============================================================

WsClient::WsClient() : WsClient(Config{}) {}

WsClient::WsClient(Config config)
    : impl_(std::make_unique<Impl>(std::move(config))) {}

WsClient::~WsClient() { close(); }

// Level 1: typed lambdas
void WsClient::on_book(std::function<void(WsBookUpdate)> cb)           { impl_->on_book = std::move(cb); }
void WsClient::on_price(std::function<void(WsPriceChange)> cb)         { impl_->on_price = std::move(cb); }
void WsClient::on_trade(std::function<void(WsLastTradePrice)> cb)      { impl_->on_trade = std::move(cb); }
void WsClient::on_tick_size(std::function<void(WsTickSizeChange)> cb)  { impl_->on_tick_size = std::move(cb); }
void WsClient::on_best_bid_ask(std::function<void(WsBestBidAsk)> cb)   { impl_->on_bba = std::move(cb); }
void WsClient::on_new_market(std::function<void(WsNewMarket)> cb)      { impl_->on_new_mkt = std::move(cb); }
void WsClient::on_market_resolved(std::function<void(WsMarketResolved)> cb) { impl_->on_mkt_resolved = std::move(cb); }
void WsClient::on_user_trade(std::function<void(WsTradeMessage)> cb)   { impl_->on_user_trade = std::move(cb); }
void WsClient::on_user_order(std::function<void(WsOrderMessage)> cb)   { impl_->on_user_order = std::move(cb); }

// Level 2+3: generic + raw
void WsClient::on_message(OnMessage cb)       { impl_->on_msg  = std::move(cb); }
void WsClient::on_raw_message(OnRawMessage cb) { impl_->on_raw  = std::move(cb); }
void WsClient::on_connect(OnConnect cb)        { impl_->on_conn = std::move(cb); }
void WsClient::on_disconnect(OnDisconnect cb)  { impl_->on_disc = std::move(cb); }
void WsClient::on_error(OnError cb)            { impl_->on_err  = std::move(cb); }

void WsClient::connect() { impl_->start(); }
void WsClient::close() { impl_->stop(); }

bool WsClient::connected() const noexcept {
    return impl_->is_connected.load(std::memory_order_acquire);
}

void WsClient::subscribe(const std::vector<std::string>& asset_ids) {
    std::lock_guard lock(impl_->sub_mutex);
    for (auto& id : asset_ids) {
        if (std::find(impl_->market_assets.begin(), impl_->market_assets.end(), id)
                == impl_->market_assets.end())
            impl_->market_assets.push_back(id);
    }
    if (impl_->is_connected.load(std::memory_order_acquire)) {
        MarketSubscribeMsg sub;
        sub.assets_ids = asset_ids;
        if (impl_->config.custom_feature_enabled) sub.custom_feature_enabled = true;
        std::string json;
        (void)glz::write_json(sub, json);
        impl_->enqueue_send(std::move(json));
    }
}

void WsClient::unsubscribe(const std::vector<std::string>& asset_ids) {
    std::lock_guard lock(impl_->sub_mutex);
    for (auto& id : asset_ids) {
        auto it = std::find(impl_->market_assets.begin(), impl_->market_assets.end(), id);
        if (it != impl_->market_assets.end())
            impl_->market_assets.erase(it);
    }
    if (impl_->is_connected.load(std::memory_order_acquire)) {
        MarketUnsubscribeMsg unsub;
        unsub.assets_ids = asset_ids;
        std::string json;
        (void)glz::write_json(unsub, json);
        impl_->enqueue_send(std::move(json));
    }
}

void WsClient::subscribe_user(const std::string& api_key,
                               const std::string& secret,
                               const std::string& passphrase,
                               const std::vector<std::string>& market_ids,
                               const std::vector<std::string>& asset_ids) {
    std::lock_guard lock(impl_->sub_mutex);
    impl_->user_auth = Impl::UserAuth{api_key, secret, passphrase, market_ids, asset_ids};
    if (impl_->is_connected.load(std::memory_order_acquire)) {
        UserSubscribeMsg sub;
        sub.auth = {api_key, secret, passphrase};
        sub.markets = market_ids;
        sub.assets_ids = asset_ids;
        if (impl_->config.custom_feature_enabled) sub.custom_feature_enabled = true;
        std::string json;
        (void)glz::write_json(sub, json);
        impl_->enqueue_send(std::move(json));
    }
}

void WsClient::send_raw(std::string_view json) {
    impl_->enqueue_send(std::string(json));
}

} // namespace polymarket
