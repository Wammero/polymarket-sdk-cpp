#pragma once

#include <polymarket/auth/l2_auth.hpp>
#include <mutex>

namespace polymarket {

/// Builder auth headers (same HMAC logic, different header names).
struct BuilderHeaders {
    std::string poly_builder_api_key;
    std::string poly_builder_passphrase;
    std::string poly_builder_signature;
    std::string poly_builder_timestamp;

    std::unordered_map<std::string, std::string> to_map() const {
        return {
            {"POLY_BUILDER_API_KEY", poly_builder_api_key},
            {"POLY_BUILDER_PASSPHRASE", poly_builder_passphrase},
            {"POLY_BUILDER_SIGNATURE", poly_builder_signature},
            {"POLY_BUILDER_TIMESTAMP", poly_builder_timestamp},
        };
    }
};

/// Builder auth — same HMAC as L2 but with POLY_BUILDER_* headers.
class BuilderAuth {
public:
    BuilderAuth(Credentials creds)
        : creds_(std::move(creds)) {
        auto decoded = base64url_decode(creds_.secret);
        hmac_ctx_.set_key(reinterpret_cast<const uint8_t*>(decoded.data()),
                          decoded.size());
        OPENSSL_cleanse(decoded.data(), decoded.size());
    }

    ~BuilderAuth() { cleanse_credentials(creds_); }

    /// Thread-safe.
    BuilderHeaders headers(std::string_view method,
                           std::string_view path,
                           std::string_view body,
                           const std::string& timestamp) {
        auto message = L2Auth::build_message(timestamp, method, path, body);
        HmacSha256 mac;
        {
            std::lock_guard<std::mutex> lock(mu_);
            mac = hmac_ctx_.sign(
                reinterpret_cast<const uint8_t*>(message.data()), message.size());
        }
        return {
            .poly_builder_api_key = creds_.apiKey,
            .poly_builder_passphrase = creds_.passphrase,
            .poly_builder_signature = base64url_encode(mac),
            .poly_builder_timestamp = timestamp,
        };
    }

private:
    Credentials creds_;
    HmacCtx hmac_ctx_;
    mutable std::mutex mu_;
};

} // namespace polymarket
