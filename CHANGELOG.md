# Changelog

## [2.1.1] - 2026-06-13 — Fix L2 HMAC key reuse on OpenSSL 3.0.2

### Fixed
- `HmacCtx::sign()` re-applied the key via `EVP_MAC_init(ctx, NULL, 0, NULL)` to
  reuse the pre-keyed context. On **OpenSSL 3.0.2** (e.g. Ubuntu 22.04) the key is
  dropped after `EVP_MAC_final()`, so the **1st sign of a context was correct but
  every later sign returned a wrong MAC** — authenticated requests after the first
  failed with `Unauthorized/Invalid api key` (the 1st order of a process placed,
  the rest were rejected). Newer OpenSSL (3.0.13+) retained the key, so the bug
  was invisible on dev machines and in CI. `HmacCtx` now stores the key and passes
  it to `EVP_MAC_init` on every `sign()` (and zeroes it on destruction); the
  fetched `EVP_MAC` + `EVP_MAC_CTX` are still reused.
- Regression test signs **distinct** messages in sequence against a fresh one-shot
  HMAC (a same-message reuse check could not catch this).

## [2.1.0] - 2026-06-12 — Poly1271 / ERC-7739 smart-contract wallet signing

Polymarket's current browser-wallet onboarding creates a **smart-contract
"deposit wallet"**, which the v2.0.0 V2 path could not sign for: `Poly1271` was
declared in the enum but never implemented, and `build_order_v2` hard-coded
`PolyGnosisSafe`. Orders from such wallets were rejected (`maker address not
allowed`, then `invalid POLY_1271 signature`). This release makes V2 order
placement work for every wallet type.

### Added
- `sign_order_v2_typed_data_sign()` — full **ERC-7739 `TypedDataSign`** signing
  for smart-contract wallets: sets the order `signer` to the account contract and
  emits the envelope `ownerSig ‖ appDomainSeparator ‖ contentsHash ‖ contentsType
  ‖ uint16(len)`. Validated by reconstructing a live Polymarket trade and
  recovering the owner via `ecrecover`.
- `sign_order_v2()` now **dispatches on `order.signature_type`**: `Poly1271` →
  ERC-7739 envelope, all other types → plain EIP-712 ECDSA (unchanged). New
  optional `account_name` / `account_version` params (default `DepositWallet`/`1`).
- `AuthenticatedClobClient` gains a `sig_type` constructor parameter (default
  `PolyGnosisSafe`, preserving v2.0.0 behavior), `set_signature_type()`,
  `signature_type()`, and `set_account_domain()`.
- `build_market_buy_v2()` (free function + `AuthenticatedClobClient` method) — a
  marketable BUY denominated in **USDC dollars** ("buy $X"), like the UI. Sizes
  `maker_amount`/`taker_amount` to the exchange's precision (USDC ≤ 2dp, shares
  ≤ 4dp), so it can't trip the `invalid amounts` (>2dp maker) or `min size: 1`
  ($1.00 minimum) errors that the share-denominated `build_order_v2` hits on a
  fractional share count.
- `ORDER_V2_EIP712_TYPE`, `SCW_ACCOUNT_NAME`, `SCW_ACCOUNT_VERSION` constants.

### Fixed
- `build_order_v2` now uses the configured signature type instead of a hard-coded
  `PolyGnosisSafe`, and sets `signer = funder` for `Poly1271` wallets.
- HTTP client sets `CURLOPT_POSTREDIR = CURL_REDIR_POST_ALL`, so the
  `clob-v2 → clob` **301 keeps the POST body**. Without it, `POST /order` was
  silently downgraded to a body-less `GET` and failed with no response. (Prefer
  `CLOB_API_URL` directly to avoid the redirect entirely.)

### Migration
- Existing callers are unaffected (defaults preserve v2.0.0 behavior). To trade
  from a current Polymarket browser wallet, pass `SignatureType::Poly1271`:
  `AuthenticatedClobClient clob(signer, creds, proxy, 137, std::string(CLOB_API_URL), SignatureType::Poly1271);`

## [2.0.0] - 2026-05-24 — CLOB V2 support

Polymarket archived the v1 SDKs on 2026-05-11 in favor of V2 (pUSD collateral,
new exchange contracts, EIP-712 domain version "2"). This release adds full
V2 trading support while keeping the legacy V1 API surface available alongside —
all V2 additions are additive, V1 callers continue to work unchanged.

### Important operational note
- As of 2026-05, `https://clob-v2.polymarket.com` issues a **301 redirect to
  `https://clob.polymarket.com`** — the legacy hostname now serves the V2
  protocol. Both `CLOB_API_URL` and `CLOB_V2_API_URL` reach the same V2
  backend; `GET /version` returns `{"version": 2}` on both. The HTTP client
  now follows redirects automatically.

### Added (V2 foundation, additive — V1 API still works)
- `ORDER_PROTOCOL_VERSION_V2 = "2"` and `CLOB_V2_API_URL = "https://clob-v2.polymarket.com"`
- Polygon/Amoy V2 exchange addresses (`POLYGON_EXCHANGE_V2 = 0xE111...996B`, `POLYGON_NEG_RISK_EXCHANGE_V2 = 0xe222...0F59`)
- pUSD collateral constants (`POLYGON_PUSD`, on-ramp / off-ramp addresses)
- `contract_config_v2()` — selects V2 exchange + pUSD by chain & neg_risk
- `SignatureType::Poly1271 = 3` — EIP-1271 smart-contract wallet signatures (V2 only)
- `OrderV2` struct — 11 EIP-712 fields (drops `taker`/`expiration`/`nonce`/`feeRateBps`, adds `timestamp`/`metadata`/`builder`)
- `order_struct_hash_v2()`, `sign_order_v2()`, `build_limit_order_v2()`

### Added (V2 client surface)
- `ClobClient::get_protocol_version()` / `is_v2()` — `GET /version` probe with cached result
- `AuthenticatedClobClient::build_order_v2()` / `place_order_v2()` — V2 trading path
- `serialize_signed_order_v2()` — V2 wire JSON (signed fields + `taker`/`expiration` outside hash + 0x-prefixed `metadata`/`builder` bytes32)
- `AuthenticatedClobClient::cancel_market_orders()` — new V2 endpoint `POST /cancel-market-orders`

### Added (WebSocket V2)
- `WsClient::Config::custom_feature_enabled` — opt-in to V2 events `new_market`, `market_resolved`, `best_bid_ask` (already-declared callbacks `on_new_market`, `on_market_resolved` now actually receive events on V2 servers)

### Notes
- L1 ClobAuth already includes `uint256 nonce` in the EIP-712 typed-data
  (`clob_auth_struct_hash` in [crypto/eip712.hpp](include/polymarket/crypto/eip712.hpp));
  no change required for V2 server compatibility.
- All V2 additions are additive — existing V1 `Order`/`sign_order`/`build_order`/
  `place_order` continue to work unchanged. Callers select V2 by invoking the
  `_v2` variants.

### Added (V2 examples)
- `examples/09_clob_v2_order_placement.cpp` — full V2 trading round-trip:
  protocol probe, V2 build/sign/place, optional `builder_code` attribution
- `examples/10_protocol_detection.cpp` — `GET /version` probe demo

### Bug fixes during V2 development
- **Amoy V2 collateral**: `contract_config_v2(ChainId::Amoy)` previously
  returned `AMOY_USDC`; corrected to `POLYGON_PUSD` per rs-clob-client-v2
  (V2 uses the same collateral address on both chains)
- **`deferExec` / `postOnly`**: added as top-level fields on the V2 POST /order
  body (required by `NewOrderV2` schema in clob-client-v2)
- **`/version` cache poisoning**: a transient transport error no longer
  permanently downgrades the client to V1; only definitive HTTP 404 or a
  reachable-but-malformed-body response caches a V1 verdict
- **`custom_feature_enabled` field leak**: WS subscribe message now uses
  `std::optional<bool>` so V1 servers (or anyone not opting into V2 custom
  features) receive the legacy subscribe payload shape unchanged

### Pending (deferred to follow-up V2.x releases)
- Additional REST endpoints: `/markets-by-token/`, `/clob-markets/`,
  `/fee-rate` (V2 dedicated route), `/data/pre-migration-orders`, builder &
  readonly API key management, `/markets/live-activity/`, `/builder/trades`,
  `/fees/builder-fees/`
- EIP-712 V2 signature snapshot cross-validation against rs-clob-client-v2

### Legacy V1 (last release: v1.0.0, branch `release/v1.x`)
V1 contracts remain on-chain; pin tag `v1.0.0` for the V1-targeted client.

## [1.0.0] - 2026-04-03

First stable release. Targets Polymarket CLOB v1 API (USDC.e collateral,
EIP-712 domain v1, exchange `0x4bFb...982E`). Polymarket archived the v1
official SDKs 2026-05-11; v2.0.0 will target the V2 API. Originally tagged
during development as `v0.1.0`.

### Added
- **Gamma API** client — markets, events, tags, series, teams with simdjson + arena allocator
- **CLOB API** client — orderbook, prices, spreads, tick sizes, market pagination
- **Authenticated CLOB** client — order placement (GTC/GTD/FOK/FAK), cancellation, portfolio queries
- **Data API** client — leaderboard, positions, trades, activity, open interest, builder stats
- **WebSocket** client — real-time book/price/trade streaming with auto-reconnect
- **RFQ** client — 11 Request-for-Quote endpoints for OTC block trading
- **Crypto** — Keccak-256, secp256k1 ECDSA, HMAC-SHA256, EIP-712
- **Auth** — L1 wallet auth (derive/create API keys), L2 HMAC request signing
- **Order builder** — exact decimal arithmetic, EIP-712 struct hashing and signing
- **Retry logic** — exponential backoff with jitter for transient failures (429, 5xx, network errors)
- **8 runnable examples** covering all APIs
- **468 test cases** across 12 test suites + integration tests with mock server
- **Live API smoke tests** — read-only validation against production endpoints
- **CI** — GitHub Actions with GCC 13/14, ASan, TSan, coverage
- **83% line coverage, 89% function coverage**

### Architecture
- Header-only except WebSocket (uSockets requires .cpp)
- Gamma JSON: simdjson on-demand + arena allocator (zero-copy string_view)
- CLOB/Data JSON: Glaze compile-time reflection
- HTTP: libcurl with keep-alive, gzip, HTTP/2, connection pooling
- Memory: Arena bump allocator, FixedStr<N>, SmallVector<T,N>
- No raw new/delete, full RAII, C++23 std::expected for error handling
