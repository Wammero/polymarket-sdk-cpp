# Migration: v1.0.0 → v2.0.0

Polymarket archived its v1 SDKs on 2026-05-11 and switched the CLOB to a new
contract suite (pUSD collateral, EIP-712 domain `"2"`, exchange
`0xE111180000d2663C0091e4f400237545B87B996B`). This SDK keeps the V1 API
surface compiling alongside V2 — every existing call still builds. You migrate
by switching to the `_v2` entry points when you're ready, not by rewriting
your file in one shot.

## TL;DR

| You had on v1.0.0 | On v2.0.0 you call |
|---|---|
| `clob.build_order(...)`        | `clob.build_order_v2(...)` |
| `clob.place_order(*signed)`    | `clob.place_order_v2(*signed_v2)` |
| `sign_order(s, order, ...)`    | `sign_order_v2(s, order_v2, ...)` |
| `build_limit_order(...)`       | `build_limit_order_v2(...)` |
| `contract_config(chain, nr)`   | `contract_config_v2(chain, nr)` |
| `Order`, `SignedOrder`         | `OrderV2`, `SignedOrderV2` |
| `CLOB_API_URL`                 | `CLOB_V2_API_URL` (both reach the V2 backend) |

V1 functions and types **still compile and still work** against the V1
exchange contracts, which remain on-chain. The exchange you actually want
to trade against is V2 (pUSD).

## What changed in the protocol

### EIP-712 order struct: 13 → 11 signed fields

| Field           | V1 | V2 | Notes |
|-----------------|:--:|:--:|-------|
| `salt`          | ✓  | ✓  | uint256 |
| `maker`         | ✓  | ✓  | address |
| `signer`        | ✓  | ✓  | address |
| `taker`         | ✓  | —  | V2: in wire JSON, **not** in signed hash |
| `tokenId`       | ✓  | ✓  | uint256 |
| `makerAmount`   | ✓  | ✓  | uint256 |
| `takerAmount`   | ✓  | ✓  | uint256 |
| `expiration`    | ✓  | —  | V2: in wire JSON, **not** in signed hash |
| `nonce`         | ✓  | —  | dropped entirely |
| `feeRateBps`    | ✓  | —  | dropped entirely |
| `side`          | ✓  | ✓  | uint8 (`BUY`=0, `SELL`=1) |
| `signatureType` | ✓  | ✓  | uint8 |
| `timestamp`     | —  | ✓  | uint256, unix seconds |
| `metadata`      | —  | ✓  | bytes32 (defaults to zero) |
| `builder`       | —  | ✓  | bytes32 builder-code attribution |

### EIP-712 domain

- `name`: `"Polymarket CTF Exchange"` (unchanged)
- `version`: `"1"` → **`"2"`**
- `verifyingContract`: `0x4bFb…982E` → **`0xE111…996B`** (neg-risk: `0xe222…0F59`)
- Same addresses on Polygon (137) and Amoy (80002)

### Wire-format JSON (`POST /order`)

Two top-level fields became required (the V1 SDK never sent them):

```json
{
  "order": { ... },
  "owner": "...",
  "orderType": "GTC",
  "deferExec": false,
  "postOnly": false
}
```

`deferExec` / `postOnly` default to `false` in this SDK; pass `true` via
`build_order_v2(..., post_only=true, defer_exec=true)`.

### Signature types

`SignatureType::Poly1271 = 3` was added for EIP-1271 smart-contract wallets.
V2 servers reject `Poly1271` against the V1 exchange — this SDK enforces the
pairing via `sign_order_v2` (always uses the V2 verifying contract).

### Collateral

USDC.e (`0x2791Bca1…`) → pUSD (`0xC011a7E1…`). Polymarket exposes a
CollateralOnramp (`0x93070a84…`) for wrapping USDC.e → pUSD.

### Host

`https://clob-v2.polymarket.com` returns a `301` to `https://clob.polymarket.com`.
Both URLs reach the same V2 backend; the HTTP client follows redirects
automatically. Either `CLOB_API_URL` or `CLOB_V2_API_URL` works.

### WebSocket

URL unchanged (`wss://ws-subscriptions-clob.polymarket.com/ws/{market,user}`).
Three event types are gated behind a new subscribe flag:

```cpp
WsClient::Config cfg;
cfg.custom_feature_enabled = true;   // ask V2 server for these events
WsClient ws{std::move(cfg)};
ws.on_new_market([](WsNewMarket m)         { /* ... */ });
ws.on_market_resolved([](WsMarketResolved m){ /* ... */ });
ws.on_best_bid_ask([](WsBestBidAsk b)      { /* ... */ });
```

When `custom_feature_enabled` is left at its default `false`, the subscribe
JSON omits the field entirely — V1 servers (and tooling that inspects the
subscribe shape) see the legacy payload.

### `GET /version` probe

```cpp
ClobClient clob{std::string(CLOB_V2_API_URL)};
if (clob.is_v2()) { /* server runs V2 */ }
auto v = clob.get_protocol_version();  // Result<uint32_t>: 1 or 2
```

Cached on success or `404`. Transient `5xx`/transport errors propagate so the
cache is never poisoned with a wrong verdict from a single bad probe.

## Side-by-side example

### v1.0.0 (your existing code)

```cpp
AuthenticatedClobClient clob(signer, creds, proxy_wallet);

auto signed_order = clob.build_order(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC);
auto resp = clob.place_order(*signed_order);
clob.cancel_order(resp->orderID);
```

### v2.0.0 (V2 path)

```cpp
// The 6th arg is the wallet's SignatureType (see docs/auth.md). Current
// Polymarket browser wallets are smart-contract "deposit wallets" → Poly1271.
AuthenticatedClobClient clob(signer, creds, proxy_wallet,
    137, std::string(CLOB_API_URL), SignatureType::Poly1271);

auto signed_order = clob.build_order_v2(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC,
    /*expiration=*/0,
    /*builder_code=*/nullptr,
    /*metadata=*/nullptr,
    /*post_only=*/false,
    /*defer_exec=*/false);
auto resp = clob.place_order_v2(*signed_order);
// Dollar-denominated alternative ("buy $X"): clob.build_market_buy_v2(token_id, "1.00", "0.50");
clob.cancel_order(resp->orderID);
```

## Pinning the legacy v1.0.0

If you specifically need V1 wire format (in-flight settlements, regression
parity, etc.), pin the v1.0.0 tag or the `release/v1.x` branch:

```cmake
FetchContent_Declare(polymarket
    GIT_REPOSITORY https://github.com/Wammero/polymarket-sdk-cpp.git
    GIT_TAG v1.0.0)     # or: GIT_TAG release/v1.x
```

## Build / compile flags

No CMake option changes required. The library still produces a single
`polymarket` target and the same set of headers. `POLYMARKET_BUILD_EXAMPLES`
now compiles 10 examples (was 8) — examples `09` and `10` cover V2.
