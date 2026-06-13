#pragma once

// L2 Auth — HMAC-SHA256 signed headers for every authenticated API request.
// Message format: "{timestamp}{METHOD}{path}{body}" → HMAC → base64url.
// The secret is decoded once; HmacCtx reuses its EVP_MAC context and re-applies
// the key per sign() (required for correctness on older OpenSSL — see hmac.hpp).

#include <polymarket/crypto/hmac.hpp>
#include <openssl/crypto.h>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

namespace polymarket {

/// API credentials (obtained via L1 auth / derive-api-key).
/// Field names match the API JSON response: apiKey, secret, passphrase.
/// Call cleanse_credentials() before discarding or use CredentialsGuard RAII wrapper.
struct Credentials {
    std::string apiKey;       // UUID string (API field: "apiKey")
    std::string secret;       // Base64url-encoded HMAC secret
    std::string passphrase;   // Raw passphrase
};

/// Zero secret material in credentials.
inline void cleanse_credentials(Credentials& c) {
    if (!c.secret.empty()) OPENSSL_cleanse(c.secret.data(), c.secret.size());
    if (!c.passphrase.empty()) OPENSSL_cleanse(c.passphrase.data(), c.passphrase.size());
}

/// L2 Auth headers for authenticated CLOB API requests (HMAC-SHA256).
struct L2Headers {
    std::string poly_address;
    std::string poly_api_key;
    std::string poly_passphrase;
    std::string poly_signature;
    std::string poly_timestamp;

    std::unordered_map<std::string, std::string> to_map() const {
        return {
            {"POLY_ADDRESS", poly_address},
            {"POLY_API_KEY", poly_api_key},
            {"POLY_PASSPHRASE", poly_passphrase},
            {"POLY_SIGNATURE", poly_signature},
            {"POLY_TIMESTAMP", poly_timestamp},
        };
    }
};

/// L2 Auth: HMAC-signed headers for every authenticated request.
/// Reuses a keyed HmacCtx so each request only runs HMAC (no EVP_MAC_fetch).
class L2Auth {
public:
    L2Auth(std::string address, Credentials creds)
        : address_(std::move(address)), creds_(std::move(creds)) {
        auto decoded_key = base64url_decode(creds_.secret);
        hmac_ctx_.set_key(reinterpret_cast<const uint8_t*>(decoded_key.data()),
                          decoded_key.size());
        OPENSSL_cleanse(decoded_key.data(), decoded_key.size());
    }

    ~L2Auth() { cleanse_credentials(creds_); }

    /// Build HMAC message: "{timestamp}{METHOD}{path}{body}"
    static std::string build_message(std::string_view timestamp,
                                      std::string_view method,
                                      std::string_view path,
                                      std::string_view body = {}) {
        std::string msg;
        msg.reserve(timestamp.size() + method.size() + path.size() + body.size());
        msg += timestamp;
        msg += method;
        msg += path;
        msg += body;
        return msg;
    }

    /// Generate L2 headers for an authenticated request. Thread-safe.
    L2Headers headers(std::string_view method,
                      std::string_view path,
                      std::string_view body,
                      const std::string& timestamp) {
        auto message = build_message(timestamp, method, path, body);
        HmacSha256 mac;
        {
            std::lock_guard<std::mutex> lock(mu_);
            mac = hmac_ctx_.sign(
                reinterpret_cast<const uint8_t*>(message.data()), message.size());
        }
        auto signature = base64url_encode(mac);

        return {
            .poly_address = address_,
            .poly_api_key = creds_.apiKey,
            .poly_passphrase = creds_.passphrase,
            .poly_signature = signature,
            .poly_timestamp = timestamp,
        };
    }

private:
    std::string address_;
    Credentials creds_;
    HmacCtx hmac_ctx_;
    mutable std::mutex mu_;
};

} // namespace polymarket
