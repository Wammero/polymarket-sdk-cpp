# Gamma API

Public market data — markets, events, tags, series, teams. No authentication needed.

```cpp
#include <polymarket/gamma/gamma_client.hpp>
using namespace polymarket;

GammaClient gamma;
```

## Markets

A market is a prediction question like "Will BTC hit $100k?". Each market has two tokens (Yes/No) traded on the CLOB.

```cpp
MarketsFilter f;
f.limit = 10;              // results per page (max 500)
f.active = true;           // only active markets
f.closed = false;           // exclude closed
f.order = "volume";        // sort by: volume, liquidity, start_date, end_date
f.ascending = false;        // descending (highest volume first)
f.tag_id = "1";            // filter by tag (optional)

auto result = gamma.get_markets(f);

for (auto& m : result->data) {
    // String fields are string_view — valid while result is alive
    printf("Q: %.*s\n", (int)m.question.size(), m.question.data());
    printf("Volume: $%.0f\n", m.volume_num);
    printf("Tokens: %.*s\n", (int)m.clob_token_ids.size(), m.clob_token_ids.data());
    printf("Active: %s, Closed: %s\n",
        m.active() ? "yes" : "no", m.closed() ? "yes" : "no");
}
```

### Get by ID or slug

```cpp
auto market = gamma.get_market("12345");
auto market = gamma.get_market_by_slug("btc-100k");
```

## Events

An event groups related markets. Example: "2024 US Election" contains markets for each state.

```cpp
EventsFilter f;
f.limit = 5;
f.active = true;

auto result = gamma.get_events(f);

for (auto& ev : result->data) {
    printf("Event: %.*s (%zu markets)\n",
        (int)ev.title.size(), ev.title.data(), ev.markets.size());
}
```

## Streaming

Process markets one by one without loading all into memory. Useful for scanning thousands of markets.

```cpp
MarketsFilter f;
f.active = true;

// Process each market without storing
gamma.for_each_market(f, [](const GammaMarket& m) {
    printf("%.*s\n", (int)m.question.size(), m.question.data());
}, /*limit_per_page=*/100, /*delay_ms=*/0, /*max_pages=*/5);
```

## Filtered fetch

Fetch only markets matching a predicate. Auto-paginates.

```cpp
auto result = gamma.get_markets_where(filter, [](const GammaMarket& m) {
    return m.volume_num > 1'000'000;  // only $1M+ volume
});

printf("Found %zu high-volume markets\n", result->data.size());
```

## Memory model

Gamma uses an **arena allocator**. String fields (`question`, `slug`, etc.) are `std::string_view` pointing into the arena. They stay valid as long as the `ArenaResult` is alive.

```cpp
auto result = gamma.get_markets(f);  // ArenaResult owns the memory

for (auto& m : result->data) {
    // OK — result is still alive
    std::string saved(m.question);  // copy to std::string if you need to store
}
// result destroyed here — string_views become invalid
```
