#pragma once

// Public (unauthenticated) CLOB API client.
// Orderbook, prices, spreads, market listings, tick sizes, fee rates.
// Uses Glaze compile-time JSON reflection — fastest C++ JSON library.
// Caches tick_size/neg_risk/fee_rate (rarely change, saves ~100ms per order).

#include <polymarket/config.hpp>
#include <polymarket/error.hpp>
#include <polymarket/http_client.hpp>
#include <polymarket/auth/l1_auth.hpp>
#include <polymarket/auth/l2_auth.hpp>
#include <polymarket/types/api.hpp>
#include <polymarket/types/book.hpp>
#include <polymarket/types/market.hpp>
#include <polymarket/types/enums.hpp>
#include <glaze/glaze.hpp>
#include <ankerl/unordered_dense.h>
#include <string>
#include <string_view>
#include <vector>

namespace polymarket {

struct VersionResponse {
    uint32_t version = 0;
};

namespace detail {
/// Escape a string for safe JSON embedding (handles \", \\, control chars).
inline std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}
} // namespace detail

// Public (unauthenticated) CLOB API client.
// Uses Glaze compile-time reflection for JSON parsing — fastest C++ JSON library.
class ClobClient {
public:
    explicit ClobClient(std::string host = std::string(CLOB_API_URL))
        : http_(std::move(host)) {
        // Sync clock offset once at startup against server /time endpoint.
        auto srv = http_.get("time");
        if (srv) {
            try {
                int64_t server_ts = std::stoll(*srv);
                int64_t local_ts  = static_cast<int64_t>(std::time(nullptr));
                clock_offset_ = server_ts - local_ts;
            } catch (...) {}
        }
    }

    // ============================================================
    // API Key Management (L1 auth — wallet signature)
    // ============================================================

    /// Derive existing API credentials using L1 wallet signature.
    /// Call this first. If you don't have credentials yet, use create_api_key().
    Result<Credentials> derive_api_key(const Signer& signer,
                                        uint64_t chain_id = 137,
                                        uint64_t nonce = 0) {
        auto ts = synced_timestamp();
        auto headers = l1_auth_headers(signer, chain_id, nonce, ts);
        auto resp = http_.get("auth/derive-api-key", headers.to_map(), {});
        if (!resp) return std::unexpected(resp.error());
        Credentials creds;
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(creds, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return creds;
    }

    /// Create new API credentials using L1 wallet signature.
    /// Fails if credentials already exist — use derive_api_key() instead.
    Result<Credentials> create_api_key(const Signer& signer,
                                        uint64_t chain_id = 137,
                                        uint64_t nonce = 0) {
        auto ts = synced_timestamp();
        auto headers = l1_auth_headers(signer, chain_id, nonce, ts);
        auto resp = http_.post("auth/api-key", {}, headers.to_map());
        if (!resp) return std::unexpected(resp.error());
        Credentials creds;
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(creds, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return creds;
    }

    /// Try derive first, fall back to create. Handles both cases.
    Result<Credentials> create_or_derive_api_key(const Signer& signer,
                                                   uint64_t chain_id = 137,
                                                   uint64_t nonce = 0) {
        auto result = derive_api_key(signer, chain_id, nonce);
        if (result) return result;
        return create_api_key(signer, chain_id, nonce);
    }

    // ============================================================
    // Health & Time
    // ============================================================

    Result<std::string> ok() { return http_.get(""); }
    Result<std::string> server_time() { return http_.get("time"); }

    // ============================================================
    // Single-token queries
    // ============================================================

    Result<MidpointResponse> midpoint(const std::string& token_id) {
        return glaze_get<MidpointResponse>("midpoint", {{"token_id", token_id}});
    }

    Result<PriceResponse> price(const std::string& token_id, Side side) {
        return glaze_get<PriceResponse>("price", {{"token_id", token_id}, {"side", to_string(side)}});
    }

    Result<SpreadResponse> spread(const std::string& token_id) {
        return glaze_get<SpreadResponse>("spread", {{"token_id", token_id}});
    }

    Result<LastTradePriceResponse> last_trade_price(const std::string& token_id) {
        return glaze_get<LastTradePriceResponse>("last-trade-price", {{"token_id", token_id}});
    }

    // Cached: rarely changes. First call → API, subsequent → cache.
    Result<TickSizeResponse> tick_size(const std::string& token_id) {
        auto it = tick_cache_.find(token_id);
        if (it != tick_cache_.end()) return it->second;
        auto r = glaze_get<TickSizeResponse>("tick-size", {{"token_id", token_id}});
        if (r) tick_cache_.emplace(token_id, *r);
        return r;
    }

    Result<NegRiskResponse> neg_risk(const std::string& token_id) {
        auto it = neg_risk_cache_.find(token_id);
        if (it != neg_risk_cache_.end()) return it->second;
        auto r = glaze_get<NegRiskResponse>("neg-risk", {{"token_id", token_id}});
        if (r) neg_risk_cache_.emplace(token_id, *r);
        return r;
    }

    Result<FeeRateResponse> fee_rate(const std::string& token_id) {
        auto it = fee_cache_.find(token_id);
        if (it != fee_cache_.end()) return it->second;
        auto r = glaze_get<FeeRateResponse>("fee-rate", {{"token_id", token_id}});
        if (r) fee_cache_.emplace(token_id, *r);
        return r;
    }

    void clear_cache() {
        tick_cache_.clear();
        neg_risk_cache_.clear();
        fee_cache_.clear();
    }

    // ============================================================
    // Orderbook
    // ============================================================

    Result<OrderBookSummary> book(const std::string& token_id) {
        return glaze_get<OrderBookSummary>("book", {{"token_id", token_id}});
    }

    // ============================================================
    // Batch queries
    // ============================================================

    // Batch midpoints: returns map {token_id: "midpoint"}
    Result<ankerl::unordered_dense::map<std::string, std::string>> midpoints(
            const std::vector<std::string>& token_ids) {
        return batch_token_map("midpoints", token_ids);
    }

    // Batch spreads: returns map {token_id: "spread"}
    Result<ankerl::unordered_dense::map<std::string, std::string>> spreads(
            const std::vector<std::string>& token_ids) {
        return batch_token_map("spreads", token_ids);
    }

    // Batch prices (POST /prices) — returns raw JSON (nested map)
    Result<std::string> prices(const std::vector<std::pair<std::string, Side>>& requests) {
        std::string body = "[";
        for (size_t i = 0; i < requests.size(); ++i) {
            if (i) body += ',';
            body += R"({"token_id":")"; body += detail::json_escape(requests[i].first);
            body += R"(","side":")"; body += to_string(requests[i].second);
            body += R"("})";
        }
        body += ']';
        return http_.post("prices", body);
    }

    // GET /prices — all token prices (raw JSON)
    Result<std::string> all_prices() { return http_.get("prices"); }

    // Batch orderbooks (POST /books)
    Result<std::vector<OrderBookSummary>> books(const std::vector<std::string>& token_ids) {
        auto resp = http_.post("books", build_token_body(token_ids));
        if (!resp) return std::unexpected(resp.error());
        std::vector<OrderBookSummary> result;
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    // Batch last trade prices (POST /last-trades-prices)
    Result<std::vector<LastTradePriceResponse>> last_trades_prices(
            const std::vector<std::string>& token_ids) {
        auto resp = http_.post("last-trades-prices", build_token_body(token_ids));
        if (!resp) return std::unexpected(resp.error());
        std::vector<LastTradePriceResponse> result;
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    // ============================================================
    // Markets (cursor-based pagination)
    // ============================================================

    Result<Page<ClobMarket>> get_markets(const std::string& next_cursor = "") {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        return glaze_get_raw<Page<ClobMarket>>("markets", p);
    }

    Result<ClobMarket> get_market(const std::string& condition_id) {
        return glaze_get<ClobMarket>("markets/" + condition_id, {});
    }

    Result<Page<ClobMarket>> get_sampling_markets(const std::string& next_cursor = "") {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        return glaze_get_raw<Page<ClobMarket>>("sampling-markets", p);
    }

    Result<Page<SimplifiedMarket>> get_simplified_markets(const std::string& next_cursor = "") {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        return glaze_get_raw<Page<SimplifiedMarket>>("simplified-markets", p);
    }

    Result<Page<SimplifiedMarket>> get_sampling_simplified_markets(const std::string& next_cursor = "") {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        return glaze_get_raw<Page<SimplifiedMarket>>("sampling-simplified-markets", p);
    }

    // ============================================================
    // Price history
    // ============================================================

    Result<PriceHistoryResponse> price_history(const std::string& token_id,
                                                PriceHistoryInterval interval,
                                                std::optional<int> fidelity = {}) {
        QueryParams p;
        p.add("market", token_id);
        p.add("interval", to_string(interval));
        p.add_opt("fidelity", fidelity);
        return glaze_get_raw<PriceHistoryResponse>("prices-history", p);
    }

protected:
    // GET → Glaze parse (simple key-value params)
    template<typename T>
    Result<T> glaze_get(std::string_view path,
                         std::initializer_list<std::pair<std::string, std::string>> params) {
        QueryParams p;
        for (auto& [k, v] : params) p.add(k, v);
        return glaze_get_raw<T>(path, p);
    }

    // GET → Glaze parse (QueryParams)
    template<typename T>
    Result<T> glaze_get_raw(std::string_view path, const QueryParams& params) {
        auto resp = http_.get(path, {}, params);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    // Build JSON body: [{"token_id":"..."},...]
    static std::string build_token_body(const std::vector<std::string>& token_ids) {
        std::string body = "[";
        for (size_t i = 0; i < token_ids.size(); ++i) {
            if (i) body += ',';
            body += R"({"token_id":")"; body += detail::json_escape(token_ids[i]); body += R"("})";
        }
        body += ']';
        return body;
    }

    // POST token_ids → parse map response {token_id: "value", ...}
    Result<ankerl::unordered_dense::map<std::string, std::string>> batch_token_map(
            std::string_view path, const std::vector<std::string>& token_ids) {
        auto resp = http_.post(path, build_token_body(token_ids));
        if (!resp) return std::unexpected(resp.error());
        // Glaze can parse into std::map — but API returns simple {key: "value"} map
        // Use Glaze to parse into std::unordered_map then convert
        std::unordered_map<std::string, std::string> tmp;
        auto ec = glz::read_json(tmp, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        ankerl::unordered_dense::map<std::string, std::string> result;
        for (auto& [k, v] : tmp) result.emplace(std::move(k), std::move(v));
        return result;
    }

    std::string synced_timestamp() const {
        int64_t ts = static_cast<int64_t>(std::time(nullptr)) + clock_offset_;
        return std::to_string(ts);
    }

public:
    /// Probe `GET /version` and cache the result. Returns 1 (V1) or 2 (V2).
    /// Only HTTP 404 (legacy host) and 2xx-with-bad-body cache a fallback to V1;
    /// transport / 5xx errors are propagated so they do not poison the cache.
    Result<uint32_t> get_protocol_version() {
        if (cached_protocol_version_ != 0) return cached_protocol_version_;
        auto resp = http_.get("version");
        if (!resp) {
            if (resp.error().is_not_found()) {
                cached_protocol_version_ = 1;
                return cached_protocol_version_;
            }
            return std::unexpected(resp.error());
        }
        VersionResponse vb;
        auto ec = glz::read_json(vb, *resp);
        if (ec || vb.version == 0) {
            cached_protocol_version_ = 1;
            return cached_protocol_version_;
        }
        cached_protocol_version_ = vb.version;
        return cached_protocol_version_;
    }

    bool is_v2() {
        auto v = get_protocol_version();
        return v && *v >= 2;
    }

protected:
    HttpClient http_;
    int64_t clock_offset_ = 0;

    // Caches for rarely-changing values
    ankerl::unordered_dense::map<std::string, TickSizeResponse> tick_cache_;
    ankerl::unordered_dense::map<std::string, NegRiskResponse>  neg_risk_cache_;
    ankerl::unordered_dense::map<std::string, FeeRateResponse>  fee_cache_;
    uint32_t cached_protocol_version_ = 0;
};

} // namespace polymarket
