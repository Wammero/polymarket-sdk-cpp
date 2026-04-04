#pragma once

// Real-Time Data Streaming (RTDS) client.
//
// Connects to wss://ws-live-data.polymarket.com and streams live trade events.
// This is a DIFFERENT endpoint from the CLOB WebSocket (ws-subscriptions-clob).
//
// The CLOB WS gives orderbook updates; RTDS gives actual executed trades with
// wallet addresses, amounts, and market metadata — useful for whale tracking,
// copy trading, and activity monitoring.
//
// Only the official TypeScript SDK (@polymarket/real-time-data-client) supports
// this endpoint. Neither the Python nor Rust SDK implements it. This C++ client
// is the first non-TypeScript implementation.
//
// Usage:
//   RtdsClient rtds;
//   rtds.on_trade([](const RtdsTrade& t) {
//       double volume = t.price * t.size;
//       if (volume > 1000)
//           printf("Whale: %s %s $%.0f on %s (%s)\n",
//               t.side.c_str(), t.outcome.c_str(), volume,
//               t.title.c_str(), t.proxyWallet.c_str());
//   });
//   rtds.on_connect([]() { printf("Connected to live feed\n"); });
//   rtds.connect();

#ifdef POLYMARKET_USE_WS

#include <polymarket/ws/ws_client.hpp>
#include <polymarket/types/rtds.hpp>
#include <glaze/glaze.hpp>
#include <functional>
#include <string>

namespace polymarket {

inline constexpr std::string_view RTDS_URL = "wss://ws-live-data.polymarket.com";

class RtdsClient {
public:
    using OnTrade      = std::function<void(RtdsTrade)>;
    using OnConnect    = std::function<void()>;
    using OnDisconnect = std::function<void(uint16_t code, const std::string& reason)>;
    using OnError      = std::function<void(const std::string& reason)>;

    struct Config {
        std::string url = std::string(RTDS_URL);
        bool auto_reconnect          = true;
        int  min_reconnect_wait_ms   = 1000;
        int  max_reconnect_wait_ms   = 30000;
        int  max_reconnect_attempts  = 0;    // 0 = unlimited
        int  ping_interval_sec       = 10;
        int  pong_timeout_sec        = 30;
    };

    RtdsClient()
        : RtdsClient(Config{}) {}

    explicit RtdsClient(Config cfg)
        : ws_(WsClient::Config{
            .url = std::move(cfg.url),
            .ping_interval_sec = cfg.ping_interval_sec,
            .pong_timeout_sec = cfg.pong_timeout_sec,
            .auto_reconnect = cfg.auto_reconnect,
            .min_reconnect_wait_ms = cfg.min_reconnect_wait_ms,
            .max_reconnect_wait_ms = cfg.max_reconnect_wait_ms,
            .max_reconnect_attempts = cfg.max_reconnect_attempts,
        })
    {
        // Intercept raw messages and parse RTDS protocol
        ws_.on_raw_message([this](const std::string& json) {
            parse_rtds_message(json);
        });
    }

    // --- Callbacks ---

    void on_trade(OnTrade cb) { on_trade_ = std::move(cb); }

    void on_connect(OnConnect cb) {
        on_conn_ = cb;
        ws_.on_connect([this, cb = std::move(cb)]() {
            // Auto-subscribe to trades on connect
            subscribe_trades();
            if (on_conn_) on_conn_();
        });
    }

    void on_disconnect(OnDisconnect cb) { ws_.on_disconnect(std::move(cb)); }
    void on_error(OnError cb) { ws_.on_error(std::move(cb)); }

    // --- Connection ---

    void connect() { ws_.connect(); }
    void close() { ws_.close(); }
    bool connected() const noexcept { return ws_.connected(); }

    // --- Subscriptions ---

    /// Subscribe to all live trades. Called automatically on connect.
    void subscribe_trades() {
        ws_.send_raw(R"({"action":"subscribe","subscriptions":[{"topic":"activity","type":"trades"}]})");
    }

    /// Unsubscribe from trades.
    void unsubscribe_trades() {
        ws_.send_raw(R"({"action":"unsubscribe","subscriptions":[{"topic":"activity","type":"trades"}]})");
    }

private:
    void parse_rtds_message(const std::string& json) {
        if (!on_trade_) return;
        if (json.empty()) return;

        // RTDS sends: {"type":"trades","payload":{...}}
        // or arrays: [{"type":"trades","payload":{...}}, ...]
        if (json.front() == '{') {
            RtdsEnvelope env{};
            auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(env, json);
            if (!ec && env.type == "trades") {
                on_trade_(std::move(env.payload));
            }
        } else if (json.front() == '[') {
            std::vector<RtdsEnvelope> envs;
            auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(envs, json);
            if (!ec) {
                for (auto& env : envs) {
                    if (env.type == "trades" && on_trade_) {
                        on_trade_(std::move(env.payload));
                    }
                }
            }
        }
    }

    WsClient ws_;
    OnTrade on_trade_;
    OnConnect on_conn_;
};

} // namespace polymarket

#endif // POLYMARKET_USE_WS
