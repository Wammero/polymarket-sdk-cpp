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

## Order signing

Orders are signed with EIP-712 using your wallet key (not HMAC). The exchange contract verifies the signature on-chain.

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
// 5. Hash with EIP-712 (chain-specific exchange contract)
// 6. Sign with secp256k1
```

## Security notes

- Private key is zeroed on `Signer` destruction and move
- HMAC context is pre-keyed — secret is only decoded once
- `SSL_VERIFY_PEER` enabled for WebSocket TLS
- Salt masked to 53 bits for IEEE 754 JSON safety
