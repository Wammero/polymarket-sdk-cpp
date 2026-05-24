# Authentication

Two-step auth for trading on Polymarket CLOB.

## Overview

```
Step 1: L1 Auth (one-time)
  Your wallet signs an EIP-712 message → send to API → get api_key, secret, passphrase

Step 2: L2 Auth (every request)
  HMAC-SHA256 of "{timestamp}{METHOD}{path}{body}" → attach as HTTP headers
```

## L1 Auth — Get API credentials

Sign a `ClobAuth` EIP-712 struct with your Ethereum private key:

```cpp
#include <polymarket/crypto/signer.hpp>
#include <polymarket/auth/l1_auth.hpp>

Signer signer("0xYOUR_PRIVATE_KEY");

// Generate L1 headers
auto timestamp = std::to_string(std::time(nullptr));
auto headers = l1_auth_headers(signer, /*chain_id=*/137, /*nonce=*/0, timestamp);

// headers.poly_address    — your wallet address
// headers.poly_signature  — EIP-712 signature
// headers.poly_timestamp  — Unix timestamp
// headers.poly_nonce      — nonce (start with 0)
```

Send these headers to `POST /auth/derive-api-key` on the CLOB API. The response gives you:
- `apiKey` — UUID string
- `secret` — base64url-encoded HMAC key
- `passphrase` — raw passphrase string

Save these. You need them for every subsequent request.

Or use the convenience methods on `ClobClient`:

```cpp
ClobClient clob;
auto creds = clob.create_or_derive_api_key(signer);  // tries derive, falls back to create
// creds->apiKey, creds->secret, creds->passphrase
```

See [`examples/06_credentials.cpp`](../examples/06_credentials.cpp) for a complete working example.

## L2 Auth — Sign requests

Every authenticated request (orders, cancels, portfolio queries) needs HMAC-signed headers:

```cpp
#include <polymarket/auth/l2_auth.hpp>

L2Auth auth(signer.address_hex(), Credentials{api_key, secret, passphrase});

// For each request:
auto headers = auth.headers("GET", "/data/orders", "", timestamp);
// headers.poly_address, poly_api_key, poly_passphrase, poly_signature, poly_timestamp
```

The `AuthenticatedClobClient` handles this automatically — you don't need to manage headers manually:

```cpp
#include <polymarket/clob/authenticated_client.hpp>

AuthenticatedClobClient clob(signer, {api_key, secret, passphrase},
    "0xYourProxyWalletAddress");  // proxy wallet from polymarket.com profile
auto orders = clob.get_orders();  // headers added automatically
```

## Order signing — V1 (legacy)

V1 orders sign 13 fields under EIP-712 domain `("Polymarket CTF Exchange", "1",
chainId, exchange_v1)`. Use `build_order` / `sign_order`:

```cpp
// build_order does everything: amounts, salt, struct hash, EIP-712 sign
auto order = clob.build_order(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC,  // GTC, GTD, FOK, FAK
    0);              // expiration (unix secs, 0 = never)

// Under the hood:
// 1. Fetch tick_size, neg_risk, fee_rate (cached)
// 2. Calculate maker/taker amounts with exact Decimal math
// 3. Generate salt (OS CSPRNG via std::random_device, masked to 53 bits for IEEE 754 safety)
// 4. Build Order struct with PolyGnosisSafe signature type + proxy as funder
// 5. Hash with EIP-712 (V1 exchange contract `0x4bFb…982E`)
// 6. Sign with secp256k1
```

## Order signing — V2 (current default, pUSD exchange)

V2 changes both the EIP-712 domain and the order struct shape:

- **Domain version** bumps to `"2"`; verifying contract is the V2 exchange
  `0xE111180000d2663C0091e4f400237545B87B996B` (neg-risk: `0xe2222d279d744050d28e00520010520000310F59`).
  Same addresses on Polygon and Amoy.
- **Order struct** drops to 11 fields. Removed: `taker`, `expiration`, `nonce`,
  `feeRateBps`. Added: `timestamp` (`uint256`), `metadata` (`bytes32`),
  `builder` (`bytes32`). `taker` and `expiration` still ride the JSON body but
  are NOT part of the signed hash.
- **`SignatureType::Poly1271 = 3`** is added for EIP-1271 smart-contract
  wallets (V2 servers only verify this against the V2 exchange).

```cpp
auto order = clob.build_order_v2(token_id, "0.55", "100", Side::Buy,
    OrderType::GTC,
    /*expiration=*/0,
    /*builder_code=*/nullptr,
    /*metadata=*/nullptr,
    /*post_only=*/false,
    /*defer_exec=*/false);
auto resp = clob.place_order_v2(*order);
```

Or build/sign directly:

```cpp
OrderV2 o = build_limit_order_v2(signer, token_id, "0.55", "100", Side::Buy,
    "0.01", SignatureType::PolyGnosisSafe, &proxy);
std::string sig = sign_order_v2(signer, o, /*chain_id=*/137, /*neg_risk=*/false);
```

The V2 wire-format JSON body sent to `POST /order` also includes top-level
`deferExec` and `postOnly` booleans (required by `NewOrderV2`), serialized by
`AuthenticatedClobClient::serialize_signed_order_v2`.

## Security notes

- Private key is zeroed on `Signer` destruction and move
- HMAC context is pre-keyed — secret is only decoded once
- `SSL_VERIFY_PEER` enabled for WebSocket and HTTP TLS
- Salt masked to 53 bits for IEEE 754 JSON safety
- V1 and V2 signing paths are isolated: `sign_order` (V1) and `sign_order_v2`
  always select the correct verifying contract via `contract_config` /
  `contract_config_v2`. Sending a V2-signed order to a V1 host (or vice versa)
  is impossible by construction.
