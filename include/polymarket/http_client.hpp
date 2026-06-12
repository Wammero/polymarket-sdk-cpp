#pragma once

// HTTP client wrapping libcurl with HFT optimizations:
// - Connection keep-alive (reuse TCP+TLS across requests)
// - gzip Accept-Encoding (618KB → 80KB for 100 gamma markets)
// - HTTP/2 multiplexing (PIPEWAIT for parallel requests on one connection)
// - Cached default headers (no malloc per request)
// - 256KB receive buffer (fewer syscalls on large responses)
// - std::move response (zero-copy for large JSON payloads)

#include <polymarket/error.hpp>
#include <polymarket/query_params.hpp>
#include <curl/curl.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace polymarket {

// HTTP headers as simple key-value pairs
using Headers = std::unordered_map<std::string, std::string>;

// RAII wrapper for curl_slist*
class CurlSlist {
public:
    CurlSlist() noexcept = default;
    ~CurlSlist() { if (list_) curl_slist_free_all(list_); }

    CurlSlist(const CurlSlist&) = delete;
    CurlSlist& operator=(const CurlSlist&) = delete;
    CurlSlist(CurlSlist&& o) noexcept : list_(o.list_) { o.list_ = nullptr; }
    CurlSlist& operator=(CurlSlist&& o) noexcept {
        if (this != &o) { if (list_) curl_slist_free_all(list_); list_ = o.list_; o.list_ = nullptr; }
        return *this;
    }

    void append(const std::string& header) {
        auto* new_list = curl_slist_append(list_, header.c_str());
        if (new_list) list_ = new_list;
    }

    curl_slist* get() const noexcept { return list_; }
    void reset() { if (list_) curl_slist_free_all(list_); list_ = nullptr; }

private:
    curl_slist* list_ = nullptr;
};

// Retry configuration for transient failures.
// Retries on: curl errors (timeout, connection refused), HTTP 429, HTTP 5xx.
// Does NOT retry on: HTTP 4xx (except 429), validation errors, successful responses.
struct RetryConfig {
    int max_retries = 3;                // 0 = no retries
    int initial_delay_ms = 200;         // first retry after ~200ms
    int max_delay_ms = 10000;           // cap backoff at 10s
    double backoff_multiplier = 2.0;    // exponential: 200, 400, 800, ...
    double jitter_factor = 0.25;        // +/- 25% randomization
};

// Synchronous HTTP client wrapping libcurl.
// One CURL handle per HttpClient instance — reused across requests (connection pool).
// Pre-allocated response buffer avoids heap churn.
// Built-in retry with exponential backoff for transient failures.
//
// Design notes:
// - Rust SDK uses reqwest with keep-alive and default settings
// - We add: TCP_NODELAY, TCP_KEEPALIVE, HTTP/2, DNS cache, pre-alloc buffer
// - Thread safety: one HttpClient per thread (not shared)
class HttpClient {
public:
    explicit HttpClient(std::string base_url,
                        int64_t connect_timeout_ms = 5000,
                        int64_t request_timeout_ms = 30000,
                        RetryConfig retry = {})
        : base_url_(std::move(base_url))
        , handle_(curl_easy_init())
        , connect_timeout_ms_(static_cast<long>(connect_timeout_ms))
        , request_timeout_ms_(static_cast<long>(request_timeout_ms))
        , retry_(retry) {
        if (!handle_) {
            return;  // will fail on first request
        }

        // --- Performance options ---
        // clob-v2.polymarket.com 301-redirects to clob.polymarket.com. Follow it,
        // and KEEP the method + body across the redirect — without POSTREDIR,
        // libcurl downgrades POST/PUT/DELETE to GET and drops the body, so order
        // placement (POST /order) silently fails.
        curl_easy_setopt(handle_, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(handle_, CURLOPT_MAXREDIRS, 3L);
        curl_easy_setopt(handle_, CURLOPT_POSTREDIR, CURL_REDIR_POST_ALL);
        curl_easy_setopt(handle_, CURLOPT_TCP_NODELAY, 1L);
        curl_easy_setopt(handle_, CURLOPT_TCP_KEEPALIVE, 1L);
        curl_easy_setopt(handle_, CURLOPT_TCP_KEEPIDLE, 60L);
        curl_easy_setopt(handle_, CURLOPT_TCP_KEEPINTVL, 30L);
        curl_easy_setopt(handle_, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2TLS);
        curl_easy_setopt(handle_, CURLOPT_BUFFERSIZE, 256 * 1024L);  // 256KB recv buffer
        curl_easy_setopt(handle_, CURLOPT_DNS_CACHE_TIMEOUT, 300L);

        // --- gzip/deflate: server compresses, curl decompresses ---
        // 1.8MB JSON → ~200KB over wire = ~9x network speedup
        curl_easy_setopt(handle_, CURLOPT_ACCEPT_ENCODING, "gzip, deflate");

        // --- HTTP/2 multiplexing: wait for existing connection ---
        // Multiple requests to same host share ONE TCP+TLS connection
        curl_easy_setopt(handle_, CURLOPT_PIPEWAIT, 1L);

        // --- Connection reuse ---
        curl_easy_setopt(handle_, CURLOPT_FORBID_REUSE, 0L);
        curl_easy_setopt(handle_, CURLOPT_FRESH_CONNECT, 0L);

        // --- Thread safety ---
        curl_easy_setopt(handle_, CURLOPT_NOSIGNAL, 1L);

        // --- Timeouts ---
        curl_easy_setopt(handle_, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(connect_timeout_ms));
        curl_easy_setopt(handle_, CURLOPT_TIMEOUT_MS, static_cast<long>(request_timeout_ms));

        // --- SSL ---
        curl_easy_setopt(handle_, CURLOPT_SSL_SESSIONID_CACHE, 1L);

        // --- Connection pool ---
        curl_easy_setopt(handle_, CURLOPT_MAXCONNECTS, 8L);

        // --- Response handling ---
        curl_easy_setopt(handle_, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(handle_, CURLOPT_WRITEDATA, &response_buf_);
        curl_easy_setopt(handle_, CURLOPT_ERRORBUFFER, error_buf_.data());

        // --- Pre-allocate response buffer ---
        response_buf_.reserve(256 * 1024);

        // --- Cache default headers (avoid rebuilding slist per request) ---
        default_headers_.append("User-Agent: polymarket-sdk-cpp/0.1.0");
        default_headers_.append("Content-Type: application/json");
        default_headers_.append("Accept: */*");
        default_headers_.append("Connection: keep-alive");
        default_headers_.append("Expect:");

        // Normalize base URL: ensure trailing slash
        if (!base_url_.empty() && base_url_.back() != '/')
            base_url_ += '/';
    }

    ~HttpClient() {
        if (handle_) curl_easy_cleanup(handle_);
    }

    // Non-copyable, movable
    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    HttpClient(HttpClient&& o) noexcept
        : base_url_(std::move(o.base_url_))
        , handle_(o.handle_)
        , response_buf_(std::move(o.response_buf_))
        , error_buf_(o.error_buf_)
        , default_headers_(std::move(o.default_headers_))
        , connect_timeout_ms_(o.connect_timeout_ms_)
        , request_timeout_ms_(o.request_timeout_ms_) {
        o.handle_ = nullptr;
        // Re-point CURL callbacks to our buffers (not the moved-from object's)
        if (handle_) {
            curl_easy_setopt(handle_, CURLOPT_WRITEDATA, &response_buf_);
            curl_easy_setopt(handle_, CURLOPT_ERRORBUFFER, error_buf_.data());
        }
    }

    HttpClient& operator=(HttpClient&& o) noexcept {
        if (this != &o) {
            if (handle_) curl_easy_cleanup(handle_);
            base_url_ = std::move(o.base_url_);
            handle_ = o.handle_;
            response_buf_ = std::move(o.response_buf_);
            error_buf_ = o.error_buf_;
            default_headers_ = std::move(o.default_headers_);
            connect_timeout_ms_ = o.connect_timeout_ms_;
            request_timeout_ms_ = o.request_timeout_ms_;
            o.handle_ = nullptr;
            if (handle_) {
                curl_easy_setopt(handle_, CURLOPT_WRITEDATA, &response_buf_);
                curl_easy_setopt(handle_, CURLOPT_ERRORBUFFER, error_buf_.data());
            }
        }
        return *this;
    }

    // --- HTTP methods (mirror Rust SDK's get/post/put/del pattern) ---

    Result<std::string> get(std::string_view path,
                            const Headers& headers = {},
                            const QueryParams& params = {}) {
        std::string url = build_url(path, params);
        return execute("GET", url, headers, {});
    }

    Result<std::string> post(std::string_view path,
                             std::string_view body = {},
                             const Headers& headers = {}) {
        std::string url = build_url(path, {});
        return execute("POST", url, headers, body);
    }

    Result<std::string> put(std::string_view path,
                            std::string_view body = {},
                            const Headers& headers = {}) {
        std::string url = build_url(path, {});
        return execute("PUT", url, headers, body);
    }

    Result<std::string> del(std::string_view path,
                            const Headers& headers = {},
                            std::string_view body = {},
                            const QueryParams& params = {}) {
        std::string url = build_url(path, params);
        return execute("DELETE", url, headers, body);
    }

    // URL-encode a string using curl
    std::string url_encode(std::string_view s) const {
        if (!handle_) return std::string(s);
        char* encoded = curl_easy_escape(handle_, s.data(), static_cast<int>(s.size()));
        if (!encoded) return std::string(s);
        std::string result(encoded);
        curl_free(encoded);
        return result;
    }

    // Parallel GET: fetch multiple paths concurrently via curl_multi.
    // Returns results in same order as input paths.
    // ~2x faster than sequential for 5 requests (one RTT vs N RTTs).
    std::vector<Result<std::string>> multi_get(
            const std::vector<std::string>& paths,
            const Headers& headers = {},
            const QueryParams& params = {}) {
        const size_t n = paths.size();
        if (n == 0) return {};
        if (n == 1) return {get(paths[0], headers, params)};

        // RAII wrapper for curl_multi handle
        struct MultiGuard {
            CURLM* m;
            MultiGuard(CURLM* h) : m(h) {}
            ~MultiGuard() { if (m) curl_multi_cleanup(m); }
            MultiGuard(const MultiGuard&) = delete;
            MultiGuard& operator=(const MultiGuard&) = delete;
        };

        CURLM* multi = curl_multi_init();
        if (!multi) {
            std::vector<Result<std::string>> err(n,
                std::unexpected(Error::internal("curl_multi_init failed")));
            return err;
        }
        MultiGuard guard(multi);

        // Per-request state (RAII: dtor cleans easy handle)
        struct ReqState {
            CURL* handle = nullptr;
            CURLM* owner = nullptr;  // multi handle that owns us
            std::string response;
            std::string url;
            CurlSlist slist;
            std::array<char, CURL_ERROR_SIZE> errbuf{};
            ~ReqState() {
                if (handle) {
                    if (owner) curl_multi_remove_handle(owner, handle);
                    curl_easy_cleanup(handle);
                }
            }
            ReqState() = default;
            ReqState(const ReqState&) = delete;
            ReqState& operator=(const ReqState&) = delete;
            ReqState(ReqState&& o) noexcept
                : handle(o.handle), owner(o.owner), response(std::move(o.response))
                , url(std::move(o.url)), slist(std::move(o.slist)), errbuf(o.errbuf) {
                o.handle = nullptr; o.owner = nullptr;
            }
            ReqState& operator=(ReqState&&) = delete;
        };
        std::vector<ReqState> reqs(n);

        // Setup handles
        for (size_t i = 0; i < n; ++i) {
            auto& r = reqs[i];
            r.url = build_url(paths[i], params);
            r.handle = curl_easy_init();
            if (!r.handle) continue;
            r.response.reserve(64 * 1024);

            curl_easy_setopt(r.handle, CURLOPT_URL, r.url.c_str());
            curl_easy_setopt(r.handle, CURLOPT_HTTPGET, 1L);
            curl_easy_setopt(r.handle, CURLOPT_TCP_NODELAY, 1L);
            curl_easy_setopt(r.handle, CURLOPT_TCP_KEEPALIVE, 1L);
            curl_easy_setopt(r.handle, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2TLS);
            curl_easy_setopt(r.handle, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(r.handle, CURLOPT_CONNECTTIMEOUT_MS, connect_timeout_ms_);
            curl_easy_setopt(r.handle, CURLOPT_TIMEOUT_MS, request_timeout_ms_);
            curl_easy_setopt(r.handle, CURLOPT_SSL_SESSIONID_CACHE, 1L);
            curl_easy_setopt(r.handle, CURLOPT_BUFFERSIZE, 256 * 1024L);
            curl_easy_setopt(r.handle, CURLOPT_DNS_CACHE_TIMEOUT, 300L);
            curl_easy_setopt(r.handle, CURLOPT_ACCEPT_ENCODING, "gzip, deflate");
            curl_easy_setopt(r.handle, CURLOPT_PIPEWAIT, 1L);
            curl_easy_setopt(r.handle, CURLOPT_WRITEFUNCTION, write_callback);
            curl_easy_setopt(r.handle, CURLOPT_WRITEDATA, &r.response);
            curl_easy_setopt(r.handle, CURLOPT_ERRORBUFFER, r.errbuf.data());
            // Store index as private pointer (safe: uintptr_t fits in void*)
            curl_easy_setopt(r.handle, CURLOPT_PRIVATE, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));

            // Headers
            r.slist.append("User-Agent: polymarket-sdk-cpp/0.1.0");
            r.slist.append("Content-Type: application/json");
            r.slist.append("Accept: */*");
            r.slist.append("Connection: keep-alive");
            r.slist.append("Expect:");
            for (const auto& [k, v] : headers)
                r.slist.append(k + ": " + v);
            curl_easy_setopt(r.handle, CURLOPT_HTTPHEADER, r.slist.get());

            curl_multi_add_handle(multi, r.handle);
            r.owner = multi;  // mark as added — dtor will remove
        }

        // Event loop — all requests fly in parallel
        int still_running = 0;
        curl_multi_perform(multi, &still_running);
        while (still_running > 0) {
            int numfds = 0;
            curl_multi_wait(multi, nullptr, 0, 1000, &numfds);
            curl_multi_perform(multi, &still_running);
        }

        // Collect results (default: error for handles that failed to init)
        std::vector<Result<std::string>> results(n,
            std::unexpected(Error::internal("request not completed")));

        CURLMsg* msg;
        int msgs_left = 0;
        while ((msg = curl_multi_info_read(multi, &msgs_left))) {
            if (msg->msg != CURLMSG_DONE) continue;

            void* priv = nullptr;
            curl_easy_getinfo(msg->easy_handle, CURLINFO_PRIVATE, &priv);
            size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(priv));

            if (msg->data.result != CURLE_OK) {
                auto& r = reqs[idx];
                std::string err = r.errbuf[0] ? r.errbuf.data()
                                               : curl_easy_strerror(msg->data.result);
                results[idx] = std::unexpected(Error::internal("GET " + r.url + ": " + err));
            } else {
                long status = 0;
                curl_easy_getinfo(msg->easy_handle, CURLINFO_RESPONSE_CODE, &status);
                if (status >= 200 && status < 300) {
                    results[idx] = std::move(reqs[idx].response);
                } else {
                    results[idx] = std::unexpected(Error::status(
                        static_cast<int>(status), "GET", reqs[idx].url, reqs[idx].response));
                }
            }
        }

        // Easy handles cleaned by ReqState dtors, multi by MultiGuard.
        return results;
    }

    const std::string& base_url() const noexcept { return base_url_; }

private:
    std::string build_url(std::string_view path, const QueryParams& params) {
        std::string url;
        url.reserve(base_url_.size() + path.size() + 128);
        url += base_url_;

        // Skip leading slash on path (base_url_ already has trailing slash)
        if (!path.empty() && path.front() == '/')
            path.remove_prefix(1);
        url += path;

        // Append query params (encode values)
        if (!params.empty()) {
            url += '?';
            bool first = true;
            for (const auto& [key, value] : params.pairs()) {
                if (!first) url += '&';
                first = false;
                url += key;
                url += '=';
                url += url_encode(value);
            }
        }
        return url;
    }

    Result<std::string> execute(std::string_view method,
                                const std::string& url,
                                const Headers& headers,
                                std::string_view body) {
        if (!handle_)
            return std::unexpected(Error::internal("CURL handle not initialized"));

        Result<std::string> last_result = std::unexpected(Error::internal("no attempt"));
        int delay_ms = retry_.initial_delay_ms;

        for (int attempt = 0; attempt <= retry_.max_retries; ++attempt) {
            if (attempt > 0) {
                // Exponential backoff with jitter
                thread_local std::mt19937 rng(std::random_device{}());
                double jitter = 1.0 + std::uniform_real_distribution<double>(
                    -retry_.jitter_factor, retry_.jitter_factor)(rng);
                int sleep_ms = static_cast<int>(delay_ms * jitter);
                std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
                delay_ms = std::min(
                    static_cast<int>(delay_ms * retry_.backoff_multiplier),
                    retry_.max_delay_ms);
            }

            last_result = execute_once(method, url, headers, body);
            if (last_result) return last_result;  // success

            // Decide whether to retry
            auto& err = last_result.error();
            bool retryable = err.is_internal()  // curl/network errors
                || err.is_rate_limited()         // HTTP 429
                || (err.is_status() && err.status_code() >= 500);  // HTTP 5xx
            if (!retryable) break;
        }

        return last_result;
    }

    Result<std::string> execute_once(std::string_view method,
                                      const std::string& url,
                                      const Headers& headers,
                                      std::string_view body) {
        // Reset per-request state (preserves connection cache + keep-alive)
        response_buf_.clear();
        error_buf_[0] = '\0';

        // URL
        curl_easy_setopt(handle_, CURLOPT_URL, url.c_str());

        // Reset sticky state from previous requests
        curl_easy_setopt(handle_, CURLOPT_CUSTOMREQUEST, nullptr);
        curl_easy_setopt(handle_, CURLOPT_POSTFIELDS, nullptr);
        curl_easy_setopt(handle_, CURLOPT_POSTFIELDSIZE, -1L);

        // Method dispatch
        if (method == "GET") {
            curl_easy_setopt(handle_, CURLOPT_HTTPGET, 1L);
        } else if (method == "POST") {
            curl_easy_setopt(handle_, CURLOPT_POST, 1L);
            curl_easy_setopt(handle_, CURLOPT_POSTFIELDS, body.data());
            curl_easy_setopt(handle_, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
        } else if (method == "PUT") {
            curl_easy_setopt(handle_, CURLOPT_CUSTOMREQUEST, "PUT");
            curl_easy_setopt(handle_, CURLOPT_POSTFIELDS, body.data());
            curl_easy_setopt(handle_, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
        } else if (method == "DELETE") {
            curl_easy_setopt(handle_, CURLOPT_CUSTOMREQUEST, "DELETE");
            if (!body.empty()) {
                curl_easy_setopt(handle_, CURLOPT_POSTFIELDS, body.data());
                curl_easy_setopt(handle_, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
            }
        }

        // Headers — use cached slist for common case (no custom headers)
        CurlSlist extra_slist;
        if (headers.empty()) {
            curl_easy_setopt(handle_, CURLOPT_HTTPHEADER, default_headers_.get());
        } else {
            extra_slist.append("User-Agent: polymarket-sdk-cpp/0.1.0");
            extra_slist.append("Content-Type: application/json");
            extra_slist.append("Accept: */*");
            extra_slist.append("Connection: keep-alive");
            extra_slist.append("Expect:");
            for (const auto& [key, value] : headers)
                extra_slist.append(key + ": " + value);
            curl_easy_setopt(handle_, CURLOPT_HTTPHEADER, extra_slist.get());
        }

        // Execute
        CURLcode res = curl_easy_perform(handle_);

        if (res != CURLE_OK) {
            std::string err_msg = error_buf_[0] ? error_buf_.data()
                                                : curl_easy_strerror(res);
            return std::unexpected(Error::internal(
                std::string(method) + " " + url + ": " + err_msg));
        }

        // Check HTTP status
        long status_code = 0;
        curl_easy_getinfo(handle_, CURLINFO_RESPONSE_CODE, &status_code);

        if (status_code < 200 || status_code >= 300) {
            return std::unexpected(Error::status(
                static_cast<int>(status_code),
                std::string(method),
                url,
                response_buf_));
        }

        return std::move(response_buf_);
    }

    static std::size_t write_callback(char* ptr, std::size_t size,
                                       std::size_t nmemb, void* userdata) {
        auto total = size * nmemb;
        static_cast<std::string*>(userdata)->append(ptr, total);
        return total;
    }

    std::string base_url_;
    CURL*       handle_;
    std::string response_buf_;
    std::array<char, CURL_ERROR_SIZE> error_buf_{};
    CurlSlist   default_headers_;  // cached — no alloc per request
    long        connect_timeout_ms_ = 5000;
    long        request_timeout_ms_ = 30000;
    RetryConfig retry_;
};

} // namespace polymarket
