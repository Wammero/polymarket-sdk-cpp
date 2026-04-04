# Changelog

## [0.1.0] - 2026-04-03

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
