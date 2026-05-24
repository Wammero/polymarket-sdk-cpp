#pragma once

// Custom WebSocket client for Polymarket real-time market data.
//
// Transport: uSockets (raw epoll) + OpenSSL TLS + custom WS frame parser.
// JSON: Glaze direct dispatch by event_type (no variant overhead).
// Reconnect: exponential backoff with PONG timeout detection.
//
// Three callback levels:
//   Level 1: ws.on_book([](WsBookUpdate b) { ... });     // typed, fastest
//   Level 2: ws.on_message([](WsMessage m) { ... });      // variant
//   Level 3: ws.on_raw_message([](const string& j) {...}); // raw JSON

#include <polymarket/config.hpp>
#include <polymarket/types/ws.hpp>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace polymarket {

/// High-performance WebSocket client for Polymarket real-time data.
///
/// Custom transport: uSockets (epoll) + OpenSSL + Glaze direct dispatch.
/// Faster than Rust SDK's tokio-tungstenite + serde on all message sizes.
///
/// == Three API levels (pick one per event type) ==
///
/// 1. TYPED LAMBDAS (recommended) — zero-overhead, type-safe:
///
///      ws.on_book([](const WsBookUpdate& book) {
///          for (auto& bid : book.bids) process(bid);
///      });
///      ws.on_price([](const WsPriceChange& p) { ... });
///      ws.on_trade([](const WsLastTradePrice& t) { ... });
///
/// 2. GENERIC CALLBACK — for custom routing:
///
///      ws.on_message([](WsMessage msg) {
///          std::visit([](auto& m) { ... }, msg);
///      });
///
/// 3. RAW JSON — for logging or custom parsers:
///
///      ws.on_raw_message([](const std::string& json) { log(json); });
///
/// == Threading ==
///
/// All callbacks fire from the I/O thread. Do NOT destroy the WsClient
/// from within a callback — this causes undefined behavior.
/// For heavy processing, move data to your own queue:
///
///      SPSCQueue<WsBookUpdate> queue(1024);
///      ws.on_book([&](const WsBookUpdate& b) { queue.push(b); });
///      // consumer thread: while (auto* b = queue.front()) { process(*b); queue.pop(); }
///
class WsClient {
public:
    // --- Callback types ---
    using OnMessage    = std::function<void(WsMessage)>;
    using OnRawMessage = std::function<void(const std::string&)>;
    using OnConnect    = std::function<void()>;
    using OnDisconnect = std::function<void(uint16_t code, const std::string& reason)>;
    using OnError      = std::function<void(const std::string& reason)>;

    struct Config {
        std::string url = std::string(WS_MARKET_URL);
        int  ping_interval_sec      = 5;
        int  pong_timeout_sec       = 15;
        bool auto_reconnect         = true;
        int  min_reconnect_wait_ms  = 1000;
        int  max_reconnect_wait_ms  = 30000;
        int  max_reconnect_attempts = 0;   // 0 = unlimited

        /// V2 server gates `new_market`/`market_resolved`/`best_bid_ask` events
        /// behind this flag — callbacks alone do not opt you in.
        bool custom_feature_enabled = false;
    };

    WsClient();
    explicit WsClient(Config config);
    ~WsClient();

    // ================================================================
    // Level 1: Typed lambdas — fastest, no variant overhead
    // ================================================================

    /// Book updates (initial dump + incremental). Most important for HFT.
    void on_book(std::function<void(WsBookUpdate)> cb);

    /// Price changes (bid/ask level updates).
    void on_price(std::function<void(WsPriceChange)> cb);

    /// Last trade price (execution reports).
    void on_trade(std::function<void(WsLastTradePrice)> cb);

    /// Tick size changes.
    void on_tick_size(std::function<void(WsTickSizeChange)> cb);

    /// Best bid/ask spread updates.
    void on_best_bid_ask(std::function<void(WsBestBidAsk)> cb);

    /// New market created.
    void on_new_market(std::function<void(WsNewMarket)> cb);

    /// Market resolved.
    void on_market_resolved(std::function<void(WsMarketResolved)> cb);

    // --- User channel (authenticated) ---

    /// Trade execution on your orders.
    void on_user_trade(std::function<void(WsTradeMessage)> cb);

    /// Order status update (placed, filled, cancelled).
    void on_user_order(std::function<void(WsOrderMessage)> cb);

    // ================================================================
    // Level 2: Generic callback (variant-based)
    // ================================================================

    void on_message(OnMessage cb);

    // ================================================================
    // Level 3: Raw JSON
    // ================================================================

    void on_raw_message(OnRawMessage cb);

    // ================================================================
    // Connection lifecycle
    // ================================================================

    void on_connect(OnConnect cb);
    void on_disconnect(OnDisconnect cb);
    void on_error(OnError cb);

    void connect();
    void close();
    bool connected() const noexcept;

    // ================================================================
    // Subscriptions
    // ================================================================

    /// Subscribe to market data for given asset/token IDs.
    void subscribe(const std::vector<std::string>& asset_ids);

    /// Unsubscribe from asset IDs.
    void unsubscribe(const std::vector<std::string>& asset_ids);

    /// Subscribe to user channel (requires WS_USER_URL in config).
    void subscribe_user(const std::string& api_key,
                        const std::string& secret,
                        const std::string& passphrase,
                        const std::vector<std::string>& market_ids = {},
                        const std::vector<std::string>& asset_ids = {});

    /// Send raw JSON frame.
    void send_raw(std::string_view json);

    WsClient(const WsClient&) = delete;
    WsClient& operator=(const WsClient&) = delete;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace polymarket
