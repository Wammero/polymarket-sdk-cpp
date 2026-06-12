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

## Protocol detection (V1 vs V2)

Polymarket runs two CLOB hosts:

| URL | Constant | Protocol |
|-----|----------|----------|
| `https://clob.polymarket.com` | `CLOB_API_URL`    | V2 (operational note: serves V2 today) |
| `https://clob-v2.polymarket.com` | `CLOB_V2_API_URL` | V2 (issues a `301` redirect to the URL above) |

The SDK's libcurl handle follows redirects (`MAXREDIRS=3`) so either URL works.
The server exposes `GET /version` returning `{"version": 1}` or `{"version": 2}`.
`ClobClient` caches the result on first call:

```cpp
ClobClient clob{std::string(CLOB_V2_API_URL)};
if (clob.is_v2()) printf("V2 (pUSD)\n");

auto v = clob.get_protocol_version();  // Result<uint32_t>: 1 or 2
```

Cache rules: success or HTTP 404 are cached; transient 5xx / transport errors
return `Error` so callers can retry without permanently downgrading the client.

## Trading — V2 (recommended, pUSD exchange)

See [Authentication](auth.md) first.

```cpp
#include <polymarket/clob/authenticated_client.hpp>

Signer signer("0xprivate_key...");
AuthenticatedClobClient clob(signer, {api_key, secret, passphrase},
    "0xYourProxyWalletAddress",
    /*chain_id=*/137,
    /*host=*/std::string(CLOB_API_URL),       // serves V2 directly (clob-v2 just 301s here)
    /*sig_type=*/SignatureType::Poly1271);     // MUST match your wallet — see auth.md

// Build, sign, and place a V2 order (EIP-712 domain v2). Signing — including the
// ERC-7739 envelope for Poly1271 smart-contract wallets — is handled per sig_type.
auto order = clob.build_order_v2(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC,           // also: GTD, FOK, FAK
    /*expiration=*/0,
    /*builder_code=*/nullptr, // optional 32-byte builder attribution
    /*metadata=*/nullptr,     // optional 32-byte metadata tag
    /*post_only=*/false,      // reject if would cross spread
    /*defer_exec=*/false);    // skip immediate match (rest only)
auto result = clob.place_order_v2(*order);

if (result) printf("Order placed: %s\n", result->orderID.c_str());

clob.cancel_order(result->orderID);
clob.cancel_market_orders();   // V2 endpoint — cancel all open market orders
```

### Buy a dollar amount ("buy $X", like the UI)

`build_order_v2` sizes in **shares**, so an arbitrary dollar target maps to a
fractional share count whose `maker_amount` can exceed USDC's 2-decimal precision
(`invalid amounts`) or fall under the **$1.00 order minimum** (`min size: 1`). For
dollar-denominated buys use `build_market_buy_v2`, which sizes the amounts in USDC:

```cpp
// Spend up to $1.00, paying no more than 0.50/share. Fills at the resting ask,
// so the actual spend is <= $1.00 (never overshoots the target).
auto order  = clob.build_market_buy_v2(token_id, /*usd=*/"1.00", /*max_price=*/"0.50");
auto result = clob.place_order_v2(*order);
```

## Trading — V1 (legacy, USDC.e exchange)

V1 contracts remain on-chain. Pin tag `v1.0.0` (or branch `release/v1.x`) if
you specifically need the V1 wire format.

```cpp
AuthenticatedClobClient clob(signer, {api_key, secret, passphrase},
    "0xYourProxyWalletAddress");  // defaults to V1 host

auto order = clob.build_order(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC);
auto result = clob.place_order(*order);

clob.cancel_order(result->orderID);
clob.cancel_orders({"id1", "id2"});
clob.cancel_all();

auto orders = clob.get_orders();
auto trades = clob.get_trades();
auto balance = clob.balance_allowance();
```
