#pragma once

// RFQ (Request-for-Quote) client — 11 endpoints for OTC-style block trading.
// Flow: create_request → create_quote → accept_quote → approve_order.
// All endpoints require L2 HMAC authentication.

#include <polymarket/auth/l2_auth.hpp>
#include <polymarket/crypto/signer.hpp>
#include <polymarket/http_client.hpp>
#include <polymarket/order/order_builder.hpp>
#include <polymarket/types/api.hpp>
#include <glaze/glaze.hpp>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace polymarket {

// ============================================================
// RFQ types (Request-for-Quote)
// Field names match API JSON (camelCase for Glaze auto-reflection).
// ============================================================

struct CreateRfqRequest {
    std::string assetIn;     // token_id or "0" for USDC
    std::string assetOut;    // token_id or "0" for USDC
    std::string amountIn;    // base units (6 decimals)
    std::string amountOut;   // base units
    int userType = 0;        // 0=EOA, 1=Proxy, 2=GnosisSafe
};

struct CreateRfqResponse {
    std::string requestId;
    int64_t expiry = 0;
};

struct CancelRfqRequestBody {
    std::string requestId;
};

struct CreateRfqQuoteRequest {
    std::string requestId;
    std::string assetIn;
    std::string assetOut;
    std::string amountIn;
    std::string amountOut;
    int userType = 0;
};

struct CreateRfqQuoteResponse {
    std::string quoteId;
};

struct CancelRfqQuoteBody {
    std::string quoteId;
};

struct RfqRequestData {
    std::string requestId;
    std::string userAddress;
    std::string proxyAddress;
    std::string token;
    std::string complement;
    std::string condition;
    std::string side;
    std::string sizeIn;
    std::string sizeOut;
    double price = 0;
    std::string acceptedQuoteId;
    std::string state;
    std::string expiry;
    std::string createdAt;
    std::string updatedAt;
};

struct RfqQuoteData {
    std::string quoteId;
    std::string requestId;
    std::string userAddress;
    std::string proxyAddress;
    std::string complement;
    std::string condition;
    std::string token;
    std::string side;
    std::string sizeIn;
    std::string sizeOut;
    double price = 0;
    std::string state;
    std::string expiry;
    std::string matchType;
    std::string createdAt;
    std::string updatedAt;
};

struct AcceptRfqQuoteRequest {
    std::string requestId;
    std::string quoteId;
    std::string owner;       // API key UUID
    uint64_t salt = 0;
    std::string maker;
    std::string signer;
    std::string taker;
    std::string tokenId;
    std::string makerAmount;
    std::string takerAmount;
    uint64_t expiration = 0;
    uint64_t nonce = 0;
    uint64_t feeRateBps = 0;
    std::string side;
    int signatureType = 0;
    std::string signature;
};

struct ApproveRfqOrderResponse {
    std::vector<std::string> tradeIds;
};

// ============================================================
// RFQ Client — all 11 endpoints, L2 authenticated
// ============================================================

class RfqClient {
public:
    RfqClient(const Signer& signer,
              Credentials creds,
              std::string host = std::string(CLOB_API_URL))
        : signer_(signer)
        , auth_(signer.address_hex(), creds)
        , creds_(std::move(creds))
        , http_(std::move(host)) {}

    // --- Create/Cancel requests ---

    Result<CreateRfqResponse> create_request(const CreateRfqRequest& req) {
        std::string body;
        (void)glz::write_json(req, body);
        return auth_post<CreateRfqResponse>("rfq/request", body);
    }

    Result<std::string> cancel_request(const std::string& request_id) {
        CancelRfqRequestBody b{request_id};
        std::string body;
        (void)glz::write_json(b, body);
        return auth_delete_raw("rfq/request", body);
    }

    // --- Create/Cancel quotes ---

    Result<CreateRfqQuoteResponse> create_quote(const CreateRfqQuoteRequest& req) {
        std::string body;
        (void)glz::write_json(req, body);
        return auth_post<CreateRfqQuoteResponse>("rfq/quote", body);
    }

    Result<std::string> cancel_quote(const std::string& quote_id) {
        CancelRfqQuoteBody b{quote_id};
        std::string body;
        (void)glz::write_json(b, body);
        return auth_delete_raw("rfq/quote", body);
    }

    // --- Query ---

    Result<Page<RfqRequestData>> get_requests(
            std::optional<std::string> state = {},
            std::optional<int> limit = {},
            const std::string& next_cursor = "") {
        QueryParams p;
        if (state) p.add("state", *state);
        if (limit) p.add("limit", std::to_string(*limit));
        if (!next_cursor.empty()) p.add("offset", next_cursor);
        return auth_get<Page<RfqRequestData>>("rfq/data/requests", p);
    }

    Result<Page<RfqQuoteData>> get_requester_quotes(
            std::optional<int> limit = {},
            const std::string& next_cursor = "") {
        QueryParams p;
        if (limit) p.add("limit", std::to_string(*limit));
        if (!next_cursor.empty()) p.add("offset", next_cursor);
        return auth_get<Page<RfqQuoteData>>("rfq/data/requester/quotes", p);
    }

    Result<Page<RfqQuoteData>> get_quoter_quotes(
            std::optional<int> limit = {},
            const std::string& next_cursor = "") {
        QueryParams p;
        if (limit) p.add("limit", std::to_string(*limit));
        if (!next_cursor.empty()) p.add("offset", next_cursor);
        return auth_get<Page<RfqQuoteData>>("rfq/data/quoter/quotes", p);
    }

    Result<RfqQuoteData> get_best_quote(const std::string& request_id) {
        QueryParams p;
        p.add("requestId", request_id);
        return auth_get<RfqQuoteData>("rfq/data/best-quote", p);
    }

    // --- Accept/Approve (with signed order) ---

    Result<std::string> accept_quote(const AcceptRfqQuoteRequest& req) {
        std::string body;
        (void)glz::write_json(req, body);
        return auth_post_raw("rfq/request/accept", body);
    }

    Result<ApproveRfqOrderResponse> approve_order(const AcceptRfqQuoteRequest& req) {
        std::string body;
        (void)glz::write_json(req, body);
        return auth_post<ApproveRfqOrderResponse>("rfq/quote/approve", body);
    }

    // --- Config ---

    Result<std::string> get_config() {
        return auth_get_raw("rfq/config", {});
    }

    // --- Helper: build accept/approve request with signed order ---

    AcceptRfqQuoteRequest build_accept_request(
            const std::string& request_id,
            const std::string& quote_id,
            const Order& order,
            const std::string& signature) {
        auto addr_hex = [](const Address20& a) {
            static constexpr char hx[] = "0123456789abcdef";
            std::string out = "0x";
            for (int i = 0; i < 20; ++i) { out += hx[a[i]>>4]; out += hx[a[i]&0xF]; }
            return out;
        };
        return AcceptRfqQuoteRequest{
            .requestId = request_id,
            .quoteId = quote_id,
            .owner = creds_.apiKey,
            .salt = order.salt,
            .maker = addr_hex(order.maker),
            .signer = addr_hex(order.signer_addr),
            .taker = addr_hex(order.taker),
            .tokenId = order.token_id,
            .makerAmount = std::to_string(order.maker_amount),
            .takerAmount = std::to_string(order.taker_amount),
            .expiration = order.expiration,
            .nonce = order.nonce,
            .feeRateBps = order.fee_rate_bps,
            .side = order.side == 0 ? "BUY" : "SELL",
            .signatureType = order.signature_type,
            .signature = signature,
        };
    }

private:
    static constexpr auto glaze_opts = glz::opts{.error_on_unknown_keys = false, .minified = true};

    std::string get_timestamp() {
        auto now = std::chrono::system_clock::now().time_since_epoch();
        return std::to_string(std::chrono::duration_cast<std::chrono::seconds>(now).count());
    }

    Headers auth_headers(std::string_view method, std::string_view path,
                          std::string_view body = {}) {
        auto ts = get_timestamp();
        return auth_.headers(method, path, body, ts).to_map();
    }

    template<typename T>
    Result<T> auth_get(std::string_view path, const QueryParams& params) {
        // HMAC message uses path WITHOUT query params (Polymarket convention)
        std::string hmac_path = "/"; hmac_path += path;
        auto hdrs = auth_headers("GET", hmac_path);
        auto resp = http_.get(path, hdrs, params);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glaze_opts>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    Result<std::string> auth_get_raw(std::string_view path, const QueryParams& params) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("GET", full_path);
        return http_.get(path, hdrs, params);
    }

    template<typename T>
    Result<T> auth_post(std::string_view path, const std::string& body) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("POST", full_path, body);
        auto resp = http_.post(path, body, hdrs);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glaze_opts>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    Result<std::string> auth_post_raw(std::string_view path, const std::string& body) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("POST", full_path, body);
        return http_.post(path, body, hdrs);
    }

    Result<std::string> auth_delete_raw(std::string_view path, const std::string& body) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("DELETE", full_path, body);
        return http_.del(path, hdrs, body, {});
    }

    const Signer& signer_;
    L2Auth auth_;
    Credentials creds_;
    HttpClient http_;
};

} // namespace polymarket
