# WebSocket

Real-time market data via WebSocket. Book updates, price changes, trades — pushed to you as they happen.

```cpp
#include <polymarket/ws/ws_client.hpp>
using namespace polymarket;

WsClient ws;
```

## How it works

1. **Subscribe** to one or more token IDs
2. **Connect** — background thread (epoll/kqueue) handles I/O
3. **Callbacks** fire when data arrives — you process it

No polling, no sleep loops. The Linux kernel wakes the thread only when data arrives.

## Subscribing

You subscribe to **token IDs** (not market IDs). A token ID represents one outcome of a market (Yes or No). Get token IDs from the Gamma API's `clob_token_ids` field.

```cpp
ws.subscribe({"token_id_1", "token_id_2"});
ws.unsubscribe({"token_id_1"});
```

Subscriptions are stored and automatically re-sent on reconnection.

## Callbacks — three levels

### Level 1: Typed (recommended)

Each callback receives exactly one struct type. No `std::visit`, no variant unwrapping.

```cpp
ws.on_book([](WsBookUpdate book) {
    // book.bids — vector<OrderBookLevel> [{price, size}, ...]
    // book.asks — same
    // book.asset_id, book.market, book.timestamp
    for (auto& bid : book.bids)
        printf("Bid %s @ %s\n", bid.price.c_str(), bid.size.c_str());
});

ws.on_price([](WsPriceChange p) {
    // p.price_changes — vector of level updates
    for (auto& c : p.price_changes)
        printf("%s %s @ %s size=%s\n",
            c.side.c_str(), c.asset_id.substr(0,10).c_str(),
            c.price.c_str(), c.size.c_str());
});

ws.on_trade([](WsLastTradePrice t) {
    // t.price, t.side, t.size, t.asset_id
    printf("Trade: %s @ %s\n", t.side.value_or("?").c_str(), t.price.c_str());
});

ws.on_tick_size([](WsTickSizeChange t) { /* t.old_tick_size, t.new_tick_size */ });
ws.on_best_bid_ask([](WsBestBidAsk b) { /* b.best_bid, b.best_ask, b.spread */ });
ws.on_new_market([](WsNewMarket m) { /* m.question, m.slug */ });
ws.on_market_resolved([](WsMarketResolved m) { /* m.winning_outcome */ });
```

> **V2 event gating** — `best_bid_ask`, `new_market`, and `market_resolved` are
> V2 "custom features" and are only emitted by the server when the subscribe
> message carries `custom_feature_enabled: true`. Setting the callbacks alone
> is not enough. Opt in via `WsClient::Config`:
>
> ```cpp
> WsClient::Config cfg;
> cfg.custom_feature_enabled = true;     // ask V2 server for these events
> WsClient ws{std::move(cfg)};
> ws.on_new_market([](WsNewMarket m) { /* ... */ });
> ws.subscribe({token_id});
> ```
>
> When the flag is left at its default (`false`), the field is omitted from the
> subscribe JSON entirely — V1 subscribers see the exact legacy shape.

### Level 2: Generic

All events come through one callback as a `WsMessage` variant.

```cpp
ws.on_message([](WsMessage msg) {
    std::visit([](auto& m) {
        using T = std::decay_t<decltype(m)>;
        if constexpr (std::is_same_v<T, WsBookUpdate>)
            printf("Book update\n");
        else if constexpr (std::is_same_v<T, WsPriceChange>)
            printf("Price change\n");
    }, msg);
});
```

### Level 3: Raw JSON

For logging or custom parsing.

```cpp
ws.on_raw_message([](const std::string& json) {
    log_file << json << "\n";
});
```

### Combining levels

You can set both typed and generic callbacks. Typed fires first (const ref), then generic (move).

## Connection lifecycle

```cpp
ws.on_connect([]() { printf("Connected\n"); });
ws.on_disconnect([](uint16_t code, const std::string& reason) {
    printf("Disconnected: %u %s\n", code, reason.c_str());
});
ws.on_error([](const std::string& reason) {
    printf("Error: %s\n", reason.c_str());
});

ws.connect();     // non-blocking — starts background thread
ws.connected();   // true/false
ws.close();       // stop and join background thread
```

## Reconnection

Auto-reconnect is enabled by default. On disconnect:
1. Wait `min_reconnect_wait_ms` (1 second)
2. Reconnect
3. If fails, double the wait (exponential backoff) up to `max_reconnect_wait_ms`
4. Re-subscribe all tokens automatically

PING/PONG heartbeat: sends PING every 5 seconds, closes connection if no PONG within 15 seconds.

## Configuration

```cpp
WsClient ws(WsClient::Config{
    .url = std::string(WS_MARKET_URL),  // or WS_USER_URL for authenticated
    .ping_interval_sec = 5,
    .pong_timeout_sec = 15,
    .auto_reconnect = true,
    .min_reconnect_wait_ms = 1000,
    .max_reconnect_wait_ms = 30000,
    .max_reconnect_attempts = 0,  // 0 = unlimited
});
```

## User channel (authenticated)

For receiving your own order and trade events:

```cpp
WsClient ws(WsClient::Config{.url = std::string(WS_USER_URL)});

ws.on_user_order([](WsOrderMessage o) {
    printf("Order %s: %s @ %s\n", o.id.c_str(), o.side.c_str(), o.price.c_str());
});
ws.on_user_trade([](WsTradeMessage t) {
    printf("Trade %s: %s %s @ %s\n",
        t.id.c_str(), t.side.c_str(), t.size.c_str(), t.price.c_str());
});

ws.subscribe_user(api_key, secret, passphrase);
ws.connect();
```

## Orderbook sort order

WebSocket book snapshots (`on_book`) arrive with:
- **bids ascending** — `bids[0]` is the *worst* (lowest) bid, `bids.back()` is the best
- **asks descending** — `asks[0]` is the *worst* (highest) ask, `asks.back()` is the best

The recommended approach is to maintain your own `std::map<double, double>` and insert all
levels on `on_book`, then apply deltas on `on_price`. This avoids sort-order confusion entirely:

```cpp
std::map<double, double> bids; // rbegin() = best bid
std::map<double, double> asks; // begin()  = best ask

ws.on_book([&](WsBookUpdate b) {
    bids.clear();
    for (auto& l : b.bids) bids[std::stod(l.price)] = std::stod(l.size);
    asks.clear();
    for (auto& l : b.asks) asks[std::stod(l.price)] = std::stod(l.size);
});

ws.on_price([&](WsPriceChange p) {
    for (auto& c : p.price_changes) {
        auto& book = (c.side == "BUY") ? bids : asks;
        double price = std::stod(c.price), size = std::stod(c.size);
        if (size > 0) book[price] = size;
        else          book.erase(price);
    }
    double best_bid = bids.rbegin()->first;
    double best_ask = asks.begin()->first;
});
```

> **Note:** `initial_dump=true` (the default) means a full book snapshot is sent immediately
> on connect — no REST prefetch via `ClobClient::books()` is needed.

## HFT pattern: callback → queue → strategy thread

```cpp
// Requires: https://github.com/rigtorp/SPSCQueue (header-only, not bundled)
#include <rigtorp/SPSCQueue.h>

rigtorp::SPSCQueue<WsBookUpdate> book_queue(4096);

ws.on_book([&](WsBookUpdate b) {
    book_queue.push(std::move(b));  // I/O thread → queue (nanoseconds)
});

// Strategy thread — bids ascending: best bid = back(), asks descending: best ask = back()
while (auto* book = book_queue.front()) {
    double bid = std::stod(book->bids.back().price);
    double ask = std::stod(book->asks.back().price);
    if (ask - bid > 0.05) place_order(...);
    book_queue.pop();
}
```
