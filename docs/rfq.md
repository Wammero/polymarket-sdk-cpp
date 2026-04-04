# RFQ (Request-for-Quote)

OTC-style block trading. Request large fills without impacting the orderbook.

```cpp
#include <polymarket/rfq/rfq_client.hpp>
using namespace polymarket;

Signer signer("0xprivate_key...");
RfqClient rfq(signer, {api_key, secret, passphrase});
```

## Flow

```
1. Requester: create_request()    → requestId
2. Quoter:    create_quote()      → quoteId
3. Requester: accept_quote()      → signs order, sends to API
4. Quoter:    approve_order()     → signs order, trade executes
```

## Create a request

```cpp
auto resp = rfq.create_request(CreateRfqRequest{
    .assetIn = token_id,       // what you want to receive
    .assetOut = "0",           // what you give ("0" = USDC)
    .amountIn = "40000000",    // amount to receive (6 decimals)
    .amountOut = "20000000",   // amount to give
    .userType = 0,             // 0=EOA, 1=Proxy, 2=GnosisSafe
});
// resp->requestId, resp->expiry
```

## Browse quotes

```cpp
auto requests = rfq.get_requests("active", 10);
auto quotes   = rfq.get_requester_quotes(10);
auto best     = rfq.get_best_quote(request_id);
```

## Accept a quote

```cpp
// Build and sign an order for the quote
Order order = build_limit_order(signer, token_id, price, size, Side::Buy, tick_size);
auto signature = sign_order(signer, order, 137, neg_risk);

auto accept_req = rfq.build_accept_request(request_id, quote_id, order, signature);
rfq.accept_quote(accept_req);
```

## Cancel

```cpp
rfq.cancel_request(request_id);
rfq.cancel_quote(quote_id);
```

## All endpoints

| Method | Path | C++ method |
|--------|------|------------|
| POST | /rfq/request | `create_request()` |
| DELETE | /rfq/request | `cancel_request()` |
| GET | /rfq/data/requests | `get_requests()` |
| POST | /rfq/quote | `create_quote()` |
| DELETE | /rfq/quote | `cancel_quote()` |
| GET | /rfq/data/requester/quotes | `get_requester_quotes()` |
| GET | /rfq/data/quoter/quotes | `get_quoter_quotes()` |
| GET | /rfq/data/best-quote | `get_best_quote()` |
| POST | /rfq/request/accept | `accept_quote()` |
| POST | /rfq/quote/approve | `approve_order()` |
| GET | /rfq/config | `get_config()` |
