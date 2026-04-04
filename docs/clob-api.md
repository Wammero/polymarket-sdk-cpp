# CLOB API

Central Limit Order Book — where trading happens. Public endpoints need no auth.

```cpp
#include <polymarket/clob/clob_client.hpp>
using namespace polymarket;

ClobClient clob;
```

## Getting a token_id

Every market has two tokens (Yes and No). You need the `token_id` to query orderbooks and trade. Get it from the Gamma API:

```cpp
GammaClient gamma;
MarketsFilter f;
f.limit = 1; f.active = true; f.order = "volume"; f.ascending = false;
auto markets = gamma.get_markets(f);

// clob_token_ids is a JSON array string: '["token_yes_id", "token_no_id"]'
// Parse the first token:
std::string tids(markets->data[0].clob_token_ids);
// ... extract token_id from the JSON array string
```

## Orderbook

```cpp
auto book = clob.book(token_id);

printf("Bids: %zu levels\n", book->bids.size());
printf("Asks: %zu levels\n", book->asks.size());

// Each level: {price: "0.55", size: "1000.0"}
// Bids are sorted ascending (worst first) → best bid = back()
// Asks are sorted descending (worst first) → best ask = back()
if (!book->bids.empty())
    printf("Best bid: %s @ %s shares\n",
        book->bids.back().price.c_str(), book->bids.back().size.c_str());
```

## Prices and spreads

```cpp
auto mid    = clob.midpoint(token_id);       // mid-market price
auto spread = clob.spread(token_id);         // bid-ask spread
auto ltp    = clob.last_trade_price(token_id); // last executed price
auto price  = clob.price(token_id, Side::Buy); // current buy/sell price
```

## Market metadata

These are cached — first call hits API, subsequent calls return instantly.

```cpp
auto ts = clob.tick_size(token_id);    // minimum price increment (0.01, 0.001, etc.)
auto nr = clob.neg_risk(token_id);     // negative risk flag
auto fr = clob.fee_rate(token_id);     // fee in basis points

clob.clear_cache();  // force re-fetch
```

## Browse markets

```cpp
auto page = clob.get_markets();  // first page, 1000 markets
// page->data        — vector<ClobMarket>
// page->next_cursor — pass to get_markets() for next page
// page->count       — total results

auto page2 = clob.get_markets(page->next_cursor);  // next page
```

## Batch queries

Fetch multiple tokens in one request:

```cpp
auto mids = clob.midpoints({"token1", "token2"});       // map<string, string>
auto sprs = clob.spreads({"token1", "token2"});
auto bks  = clob.books({"token1", "token2"});            // vector<OrderBookSummary>
auto ltps = clob.last_trades_prices({"token1", "token2"});
```

## Trading (authenticated)

See [Authentication](auth.md) first.

```cpp
#include <polymarket/clob/authenticated_client.hpp>

Signer signer("0xprivate_key...");
AuthenticatedClobClient clob(signer, {api_key, secret, passphrase},
    "0xYourProxyWalletAddress");  // from polymarket.com profile

// Build, sign, and place an order in one call
auto order = clob.build_order(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC);  // also: GTD, FOK, FAK
auto result = clob.place_order(*order);

if (result && result->success)
    printf("Order placed: %s\n", result->orderID.c_str());

// Cancel
clob.cancel_order(result->orderID);
clob.cancel_orders({"id1", "id2"});  // batch
clob.cancel_all();                    // all open orders

// Query portfolio
auto orders = clob.get_orders();
auto trades = clob.get_trades();
auto balance = clob.balance_allowance();
```
