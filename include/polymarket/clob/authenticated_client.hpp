#pragma once

// Authenticated CLOB client — trading endpoints with HMAC-signed headers.
// Extends ClobClient (public endpoints) with order placement, cancellation,
// and portfolio queries. Every request is signed with L2 auth (HMAC-SHA256).
//
// Usage:
//   Signer signer("0xprivate_key...");
//   AuthenticatedClobClient clob(signer, {api_key, secret, passphrase},
//       "0xProxyWalletAddress");
//   auto order = clob.build_order(token_id, "0.55", "100", Side::Buy);
//   auto result = clob.place_order(*order);

#include <polymarket/clob/clob_client.hpp>
#include <polymarket/auth/l2_auth.hpp>
#include <polymarket/crypto/signer.hpp>
#include <polymarket/order/order_builder.hpp>
#include <polymarket/types/api.hpp>
#include <chrono>
#include <string>

namespace polymarket {

/// Authenticated CLOB client — extends ClobClient with trading endpoints.
/// All private endpoints include L2 HMAC auth headers.
///
/// Usage:
///   Signer signer("0xprivate_key...");
///   AuthenticatedClobClient clob(signer, credentials, "0xProxyWallet");
///   auto order = clob.build_order("token_id", "0.55", "100", Side::Buy);
///   auto result = clob.place_order(*order);
class AuthenticatedClobClient : public ClobClient {
public:
    /// proxy_address: your Polymarket proxy wallet (0x-prefixed hex).
    /// Required for order placement (funder/maker in signed orders).
    /// Find it on polymarket.com → Profile → Deposit address.
    ///
    /// sig_type: how orders are signed, MUST match how your wallet was created:
    ///   EOA            — a plain externally-owned account (funds on the EOA)
    ///   PolyProxy      — browser-wallet 1167 proxy (classic MetaMask onboarding)
    ///   PolyGnosisSafe — email/Magic (Gnosis Safe) proxy  [default, legacy]
    ///   Poly1271       — smart-contract "deposit wallet" (the current Polymarket
    ///                    browser-wallet onboarding); signed via ERC-7739.
    AuthenticatedClobClient(const Signer& signer,
                             Credentials creds,
                             const std::string& proxy_address = "",
                             uint64_t chain_id = 137,
                             std::string host = std::string(CLOB_API_URL),
                             SignatureType sig_type = SignatureType::PolyGnosisSafe)
        : ClobClient(std::move(host))
        , signer_(signer)
        , auth_(signer.address_hex(), creds)
        , creds_(std::move(creds))
        , chain_id_(chain_id)
        , sig_type_(sig_type)
    {
        if (!proxy_address.empty()) {
            // Validate address length: "0x" + 40 hex chars = 42, or 40 hex chars
            std::string_view stripped = proxy_address;
            if (stripped.size() >= 2 && stripped[0] == '0' && stripped[1] == 'x')
                stripped.remove_prefix(2);
            if (stripped.size() != 40)
                throw std::invalid_argument("proxy_address must be 20 bytes (40 hex chars)");
            auto h = from_hex(proxy_address);
            std::memcpy(proxy_.data(), h.data(), 20);
            has_proxy_ = true;
        }
    }

    ~AuthenticatedClobClient() { cleanse_credentials(creds_); }

    /// Signature type used when building orders (see the constructor).
    void set_signature_type(SignatureType t) { sig_type_ = t; }
    SignatureType signature_type() const { return sig_type_; }

    /// Override the maker account's EIP-712 domain for Poly1271 (ERC-7739)
    /// signing. Defaults to Polymarket's "DepositWallet" / "1"; only change it
    /// if your wallet's `eip712Domain()` (ERC-5267) reports something else.
    void set_account_domain(std::string name, std::string version) {
        account_name_ = std::move(name);
        account_version_ = std::move(version);
    }

    // ============================================================
    // Order building + signing (all-in-one)
    // ============================================================

    /// Build, sign, and return a ready-to-post SignedOrder.
    /// Fetches tick_size, neg_risk, fee_rate from cache/API.
    Result<SignedOrder> build_order(const std::string& token_id,
                                     std::string_view price,
                                     std::string_view size,
                                     Side side,
                                     OrderType order_type = OrderType::GTC,
                                     uint64_t expiration = 0) {
        // Fetch metadata (cached after first call)
        auto ts = tick_size(token_id);
        if (!ts) return std::unexpected(ts.error());
        auto nr = neg_risk(token_id);
        if (!nr) return std::unexpected(nr.error());
        auto fr = fee_rate(token_id);
        if (!fr) return std::unexpected(fr.error());

        // Convert tick_size double to string (0.01 → "0.01")
        auto tick_str = [](double t) -> std::string {
            if (t >= 0.1)    return "0.1";
            if (t >= 0.01)   return "0.01";
            if (t >= 0.001)  return "0.001";
            return "0.0001";
        };

        auto order = build_limit_order(
            signer_, token_id, price, size, side,
            tick_str(ts->minimum_tick_size),
            static_cast<uint64_t>(fr->base_fee), 0,
            SignatureType::PolyGnosisSafe,
            has_proxy_ ? &proxy_ : nullptr);
        order.expiration = expiration;

        // Sign
        auto signature = sign_order(signer_, order, chain_id_, nr->neg_risk);

        return SignedOrder{
            .order = std::move(order),
            .signature = std::move(signature),
            .order_type = order_type,
            .owner = creds_.apiKey,
        };
    }

    // ============================================================
    // POST /order — place a single order
    // ============================================================

    Result<PostOrderResponse> place_order(const SignedOrder& signed_order) {
        auto body = serialize_signed_order(signed_order);
        return auth_post<PostOrderResponse>("order", body);
    }

    // ============================================================
    // V2 — order build / sign / place
    // ============================================================

    Result<SignedOrderV2> build_order_v2(const std::string& token_id,
                                          std::string_view price,
                                          std::string_view size,
                                          Side side,
                                          OrderType order_type = OrderType::GTC,
                                          uint64_t expiration = 0,
                                          const Bytes32* builder_code = nullptr,
                                          const Bytes32* metadata = nullptr,
                                          bool post_only = false,
                                          bool defer_exec = false) {
        auto ts = tick_size(token_id);
        if (!ts) return std::unexpected(ts.error());
        auto nr = neg_risk(token_id);
        if (!nr) return std::unexpected(nr.error());

        auto tick_str = [](double t) -> std::string {
            if (t >= 0.1)    return "0.1";
            if (t >= 0.01)   return "0.01";
            if (t >= 0.001)  return "0.001";
            return "0.0001";
        };

        auto order = build_limit_order_v2(
            signer_, token_id, price, size, side,
            tick_str(ts->minimum_tick_size),
            sig_type_,
            has_proxy_ ? &proxy_ : nullptr,
            builder_code, metadata);
        order.expiration = expiration;

        // Poly1271 (ERC-1271/7739 smart-contract wallets): the order's `signer`
        // field is the contract account itself, which validates the owner's sig.
        if (sig_type_ == SignatureType::Poly1271 && has_proxy_)
            order.signer_addr = proxy_;

        auto signature = sign_order_v2(signer_, order, chain_id_, nr->neg_risk,
                                       account_name_, account_version_);

        return SignedOrderV2{
            .order = std::move(order),
            .signature = std::move(signature),
            .order_type = order_type,
            .owner = creds_.apiKey,
            .defer_exec = defer_exec,
            .post_only = post_only,
        };
    }

    /// Build a signed V2 marketable BUY for a dollar amount (like the UI's
    /// "buy $X"), instead of a share count. Use this for small/odd-priced orders:
    /// build_order_v2 sizes in shares, so a fractional share count produces a
    /// maker amount with >2 decimals (rejected) or trips the $1.00 minimum.
    /// `max_price` caps the price per share; the order fills at the resting ask,
    /// so the actual spend is ≤ usd. Signing follows the configured signature type.
    Result<SignedOrderV2> build_market_buy_v2(const std::string& token_id,
                                              std::string_view usd,
                                              std::string_view max_price,
                                              OrderType order_type = OrderType::FOK,
                                              const Bytes32* builder_code = nullptr,
                                              const Bytes32* metadata = nullptr,
                                              bool post_only = false,
                                              bool defer_exec = false) {
        auto nr = neg_risk(token_id);
        if (!nr) return std::unexpected(nr.error());

        auto order = polymarket::build_market_buy_v2(
            signer_, token_id, usd, max_price, sig_type_,
            has_proxy_ ? &proxy_ : nullptr, builder_code, metadata);
        if (sig_type_ == SignatureType::Poly1271 && has_proxy_)
            order.signer_addr = proxy_;

        auto signature = sign_order_v2(signer_, order, chain_id_, nr->neg_risk,
                                       account_name_, account_version_);
        return SignedOrderV2{
            .order = std::move(order),
            .signature = std::move(signature),
            .order_type = order_type,
            .owner = creds_.apiKey,
            .defer_exec = defer_exec,
            .post_only = post_only,
        };
    }

    Result<PostOrderResponse> place_order_v2(const SignedOrderV2& signed_order) {
        auto body = serialize_signed_order_v2(signed_order);
        return auth_post<PostOrderResponse>("order", body);
    }

    Result<CancelOrdersResponse> cancel_market_orders() {
        return auth_post<CancelOrdersResponse>("cancel-market-orders", "{}");
    }

    // ============================================================
    // POST /orders — place multiple orders
    // ============================================================

    Result<std::vector<PostOrderResponse>> place_orders(const std::vector<SignedOrder>& orders) {
        std::string body = "[";
        for (size_t i = 0; i < orders.size(); ++i) {
            if (i) body += ',';
            body += serialize_signed_order(orders[i]);
        }
        body += ']';
        return auth_post<std::vector<PostOrderResponse>>("orders", body);
    }

    // ============================================================
    // DELETE /order — cancel single order
    // ============================================================

    Result<CancelOrdersResponse> cancel_order(const std::string& order_id) {
        std::string body = R"({"orderID":")" + detail::json_escape(order_id) + R"("})";
        return auth_delete<CancelOrdersResponse>("order", body);
    }

    // ============================================================
    // DELETE /orders — cancel multiple orders
    // ============================================================

    Result<CancelOrdersResponse> cancel_orders(const std::vector<std::string>& order_ids) {
        std::string body = "[";
        for (size_t i = 0; i < order_ids.size(); ++i) {
            if (i) body += ',';
            body += '"'; body += detail::json_escape(order_ids[i]); body += '"';
        }
        body += ']';
        return auth_delete<CancelOrdersResponse>("orders", body);
    }

    // ============================================================
    // DELETE /cancel-all — cancel all open orders
    // ============================================================

    Result<CancelOrdersResponse> cancel_all() {
        return auth_delete<CancelOrdersResponse>("cancel-all", "{}");
    }

    // ============================================================
    // GET /data/orders — list my open orders
    // ============================================================

    Result<Page<OpenOrderResponse>> get_orders(
            const std::string& next_cursor = "",
            std::optional<std::string> market = {},
            std::optional<std::string> asset_id = {}) {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        if (market) p.add("market", *market);
        if (asset_id) p.add("asset_id", *asset_id);
        return auth_get<Page<OpenOrderResponse>>("data/orders", p);
    }

    // ============================================================
    // GET /data/order/{id} — get single order
    // ============================================================

    Result<OpenOrderResponse> get_order(const std::string& order_id) {
        return auth_get<OpenOrderResponse>("data/order/" + order_id, {});
    }

    // ============================================================
    // GET /data/trades — list my trades
    // ============================================================

    Result<Page<TradeResponseClob>> get_trades(
            const std::string& next_cursor = "",
            std::optional<std::string> market = {},
            std::optional<std::string> asset_id = {}) {
        QueryParams p;
        if (!next_cursor.empty()) p.add("next_cursor", next_cursor);
        if (market) p.add("market", *market);
        if (asset_id) p.add("asset_id", *asset_id);
        return auth_get<Page<TradeResponseClob>>("data/trades", p);
    }

    // ============================================================
    // GET /balance-allowance
    // ============================================================

    Result<BalanceAllowanceResponse> balance_allowance(
            const std::string& asset_type = "COLLATERAL",
            std::optional<std::string> token_id = {},
            SignatureType sig_type = SignatureType::PolyProxy) {
        QueryParams p;
        p.add("asset_type", asset_type);
        if (token_id) p.add("token_id", *token_id);
        p.add("signature_type", std::to_string(static_cast<int>(sig_type)));
        return auth_get<BalanceAllowanceResponse>("balance-allowance", p);
    }

private:
    std::string get_timestamp() {
        return synced_timestamp();
    }

    Headers auth_headers(std::string_view method, std::string_view path,
                          std::string_view body = {}) {
        auto ts = get_timestamp();
        auto h = auth_.headers(method, path, body, ts);
        return h.to_map();
    }

    template<typename T>
    Result<T> auth_get(std::string_view path, const QueryParams& params) {
        // HMAC message uses path WITHOUT query params (Polymarket convention)
        std::string hmac_path = "/";
        hmac_path += path;
        auto hdrs = auth_headers("GET", hmac_path);
        auto resp = http().get(path, hdrs, params);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    template<typename T>
    Result<T> auth_post(std::string_view path, const std::string& body) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("POST", full_path, body);
        auto resp = http().post(path, body, hdrs);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    template<typename T>
    Result<T> auth_delete(std::string_view path, const std::string& body) {
        std::string full_path = "/"; full_path += path;
        auto hdrs = auth_headers("DELETE", full_path, body);
        auto resp = http().del(path, hdrs, body, {});
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    // Access base class http client
    HttpClient& http() { return ClobClient::http_; }

    /// Serialize SignedOrder to JSON matching Rust SDK format exactly.
    static std::string serialize_signed_order(const SignedOrder& s) {
        // Write address as EIP-55 checksummed hex (API may validate casing)
        auto write_addr = [](std::string& out, const Address20& a) {
            static constexpr char hx[] = "0123456789abcdef";
            // First get lowercase hex
            char hex_chars[40];
            for (int i = 0; i < 20; ++i) {
                hex_chars[i*2]   = hx[a[i] >> 4];
                hex_chars[i*2+1] = hx[a[i] & 0xF];
            }
            // EIP-55: hash the lowercase hex, uppercase if hash nibble >= 8
            auto hash = keccak256(reinterpret_cast<const uint8_t*>(hex_chars), 40);
            out += "0x";
            for (int i = 0; i < 40; ++i) {
                uint8_t nibble = (hash[i/2] >> ((i%2==0) ? 4 : 0)) & 0xF;
                if (nibble >= 8 && hex_chars[i] >= 'a')
                    out += static_cast<char>(hex_chars[i] - 32);
                else
                    out += hex_chars[i];
            }
        };

        auto side_str = s.order.side == 0 ? "BUY" : "SELL";
        auto type_str = [&]() -> const char* {
            switch (s.order_type) {
                case OrderType::GTC: return "GTC";
                case OrderType::GTD: return "GTD";
                case OrderType::FOK: return "FOK";
                case OrderType::FAK: return "FAK";
            }
            return "GTC";
        }();

        // JSON format: signature INSIDE order object (matches Python SDK which works).
        std::string j;
        j.reserve(700);
        j += R"({"order":{"salt":)"; j += std::to_string(s.order.salt);
        j += R"(,"maker":")"; write_addr(j, s.order.maker);
        j += R"(","signer":")"; write_addr(j, s.order.signer_addr);
        j += R"(","taker":")"; write_addr(j, s.order.taker);
        j += R"(","tokenId":")"; j += detail::json_escape(s.order.token_id);
        j += R"(","makerAmount":")"; j += std::to_string(s.order.maker_amount);
        j += R"(","takerAmount":")"; j += std::to_string(s.order.taker_amount);
        j += R"(","expiration":")"; j += std::to_string(s.order.expiration);
        j += R"(","nonce":")"; j += std::to_string(s.order.nonce);
        j += R"(","feeRateBps":")"; j += std::to_string(s.order.fee_rate_bps);
        j += R"(","side":")"; j += side_str;
        j += R"(","signatureType":)"; j += std::to_string(s.order.signature_type);
        j += R"(,"signature":")"; j += detail::json_escape(s.signature);
        j += R"("},"owner":")"; j += detail::json_escape(s.owner);
        j += R"(","orderType":")"; j += type_str;
        j += R"(")";
        j += R"(})";
        return j;
    }

public:
    /// `deferExec` and `postOnly` are top-level fields on the V2 wire body
    /// (per NewOrderV2 schema in clob-client-v2), not nested under `order`.
    static std::string serialize_signed_order_v2(const SignedOrderV2& s) {
        auto write_addr = [](std::string& out, const Address20& a) {
            static constexpr char hx[] = "0123456789abcdef";
            char hex_chars[40];
            for (int i = 0; i < 20; ++i) {
                hex_chars[i*2]   = hx[a[i] >> 4];
                hex_chars[i*2+1] = hx[a[i] & 0xF];
            }
            auto hash = keccak256(reinterpret_cast<const uint8_t*>(hex_chars), 40);
            out += "0x";
            for (int i = 0; i < 40; ++i) {
                uint8_t nibble = (hash[i/2] >> ((i%2==0) ? 4 : 0)) & 0xF;
                if (nibble >= 8 && hex_chars[i] >= 'a')
                    out += static_cast<char>(hex_chars[i] - 32);
                else
                    out += hex_chars[i];
            }
        };
        auto write_bytes32 = [](std::string& out, const Bytes32& b) {
            static constexpr char hx[] = "0123456789abcdef";
            out += "0x";
            for (int i = 0; i < 32; ++i) {
                out += hx[b[i] >> 4];
                out += hx[b[i] & 0xF];
            }
        };

        auto side_str = s.order.side == 0 ? "BUY" : "SELL";
        auto type_str = [&]() -> const char* {
            switch (s.order_type) {
                case OrderType::GTC: return "GTC";
                case OrderType::GTD: return "GTD";
                case OrderType::FOK: return "FOK";
                case OrderType::FAK: return "FAK";
            }
            return "GTC";
        }();

        std::string j;
        j.reserve(900);
        j += R"({"order":{"salt":)"; j += std::to_string(s.order.salt);
        j += R"(,"maker":")"; write_addr(j, s.order.maker);
        j += R"(","signer":")"; write_addr(j, s.order.signer_addr);
        j += R"(","taker":")"; write_addr(j, s.order.taker);
        j += R"(","tokenId":")"; j += detail::json_escape(s.order.token_id);
        j += R"(","makerAmount":")"; j += std::to_string(s.order.maker_amount);
        j += R"(","takerAmount":")"; j += std::to_string(s.order.taker_amount);
        j += R"(","side":")"; j += side_str;
        j += R"(","signatureType":)"; j += std::to_string(s.order.signature_type);
        j += R"(,"timestamp":")"; j += std::to_string(s.order.timestamp);
        j += R"(","expiration":")"; j += std::to_string(s.order.expiration);
        j += R"(","metadata":")"; write_bytes32(j, s.order.metadata);
        j += R"(","builder":")"; write_bytes32(j, s.order.builder);
        j += R"(","signature":")"; j += detail::json_escape(s.signature);
        j += R"("},"owner":")"; j += detail::json_escape(s.owner);
        j += R"(","orderType":")"; j += type_str;
        j += R"(","deferExec":)"; j += (s.defer_exec ? "true" : "false");
        j += R"(,"postOnly":)";   j += (s.post_only  ? "true" : "false");
        j += R"(})";
        return j;
    }

private:
    const Signer& signer_;
    L2Auth auth_;
    Credentials creds_;
    uint64_t chain_id_;
    Address20 proxy_{};
    bool has_proxy_ = false;
    SignatureType sig_type_ = SignatureType::PolyGnosisSafe;
    // EIP-712 domain of the maker account, used only for Poly1271 (ERC-7739).
    std::string account_name_    = std::string(SCW_ACCOUNT_NAME);
    std::string account_version_ = std::string(SCW_ACCOUNT_VERSION);
};

} // namespace polymarket
