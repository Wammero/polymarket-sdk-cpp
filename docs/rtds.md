# RTDS — Real-Time Data Streaming

Live trade feed from `wss://ws-live-data.polymarket.com`. Every executed trade on Polymarket is pushed in real time — wallet address, amount, price, market, outcome.

This is a **different endpoint** from the CLOB WebSocket (`ws-subscriptions-clob`):

| | CLOB WebSocket | RTDS |
|---|---|---|
| URL | `ws-subscriptions-clob.polymarket.com` | `ws-live-data.polymarket.com` |
| Data | Orderbook updates, price levels | Executed trades with wallet info |
| Use case | HFT, market making, price alerts | Whale tracking, copy trading, analytics |
| SDK class | `WsClient` | `RtdsClient` |

Only the official TypeScript SDK supports RTDS. This C++ SDK is the first non-TypeScript implementation.

## Quick Start

```cpp
#include <polymarket/rtds/rtds_client.hpp>
using namespace polymarket;

RtdsClient rtds;

rtds.on_trade([](RtdsTrade t) {
    double volume = t.price * t.size;
    printf("%s %s $%.0f on \"%s\" by %s\n",
        t.side.c_str(), t.outcome.c_str(), volume,
        t.title.c_str(), t.proxyWallet.c_str());
});

rtds.on_connect([]() { printf("Connected\n"); });
rtds.connect();  // auto-subscribes to trades
```

## RtdsTrade fields

| Field | Type | Description |
|-------|------|-------------|
| `asset` | string | Token ID |
| `slug` | string | Market slug (e.g. `"will-btc-hit-100k"`) |
| `title` | string | Market question |
| `outcome` | string | `"Yes"` or `"No"` |
| `price` | double | Execution price (0.0 to 1.0) |
| `size` | double | Number of shares |
| `side` | string | `"BUY"` or `"SELL"` |
| `proxyWallet` | string | Trader's proxy wallet address |
| `transactionHash` | string | Polygon transaction hash |
| `timestamp` | int64 | Unix timestamp |
| `pseudonym` | optional string | Trader's display name |
| `conditionId` | optional string | Market condition ID |
| `eventSlug` | optional string | Parent event slug |

Volume in USD = `price * size`.

## Whale Tracker Pattern

Combine RTDS with the Data API for rich context on each trade:

```cpp
#include <polymarket/rtds/rtds_client.hpp>
#include <polymarket/data/data_client.hpp>

DataClient data;
RtdsClient rtds;

rtds.on_trade([&](RtdsTrade t) {
    double volume = t.price * t.size;
    if (volume < 500) return;  // skip small trades

    // Wallet PnL
    auto lb = data.leaderboard({}, {}, t.proxyWallet, "ALL");
    if (lb && !lb->empty())
        printf("PnL: $%.2f\n", (*lb)[0].pnl);

    // Trade count (is this a new player?)
    auto traded = data.traded(t.proxyWallet);
    if (traded && traded->traded <= 10)
        printf("NEW PLAYER with only %d trades!\n", traded->traded);

    // Win/loss from closed positions
    auto closed = data.closed_positions(t.proxyWallet, 50);
    if (closed) {
        int wins = 0, losses = 0;
        for (auto& p : *closed) {
            if (p.realizedPnl > 0) wins++;
            else if (p.realizedPnl < 0) losses++;
        }
        if (wins + losses > 0)
            printf("Win rate: %.0f%%\n", 100.0 * wins / (wins + losses));
    }
});

rtds.connect();
```

See [`examples/08_whale_tracker.cpp`](../examples/08_whale_tracker.cpp) for a complete runnable example.

## Configuration

```cpp
RtdsClient rtds(RtdsClient::Config{
    .url = "wss://ws-live-data.polymarket.com",  // default
    .auto_reconnect = true,
    .min_reconnect_wait_ms = 1000,
    .max_reconnect_wait_ms = 30000,
    .max_reconnect_attempts = 0,  // 0 = unlimited
    .ping_interval_sec = 10,
    .pong_timeout_sec = 30,
});
```

## Using both WebSockets

You can run CLOB WS and RTDS simultaneously — they are independent connections:

```cpp
WsClient ws;          // orderbook updates
RtdsClient rtds;      // live trades

ws.on_book([](WsBookUpdate b) { /* maintain local book */ });
rtds.on_trade([](RtdsTrade t) { /* whale alerts */ });

ws.subscribe({"token123"});
ws.connect();
rtds.connect();
```

## Protocol Details

RTDS uses a different protocol from the CLOB WebSocket:

**Subscribe:**
```json
{"action":"subscribe","subscriptions":[{"topic":"activity","type":"trades"}]}
```

**Messages:**
```json
{"type":"trades","payload":{"asset":"...","slug":"...","title":"...","outcome":"Yes","price":0.65,"size":1000,"side":"BUY","proxyWallet":"0x...","transactionHash":"0x...","timestamp":1700000000}}
```

The `RtdsClient` handles this automatically — just set `on_trade` and call `connect()`.
