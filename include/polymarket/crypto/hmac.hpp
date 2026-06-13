#pragma once

// HMAC-SHA256 + Base64url — used for L2 API authentication.
// HmacCtx reuses the fetched EVP_MAC + context to avoid per-call fetch/alloc;
// the key is re-applied on every sign() (reuse via NULL-key init is broken on
// OpenSSL 3.0.2 — see HmacCtx::sign). Base64url uses a custom LUT encoder.

#include <openssl/evp.h>
#include <openssl/params.h>
#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace polymarket {

/// HMAC-SHA256 result (32 bytes).
using HmacSha256 = std::array<uint8_t, 32>;

/// Reusable HMAC-SHA256 context — amortizes the one-time EVP_MAC_fetch +
/// EVP_MAC_CTX_new. Each sign() re-applies the stored key then update+final;
/// reusing the key via EVP_MAC_init(ctx, NULL, ...) is NOT safe — OpenSSL 3.0.2
/// drops the key after final() and returns a wrong MAC on the 2nd+ call.
class HmacCtx {
    EVP_MAC* mac_ = nullptr;
    EVP_MAC_CTX* base_ = nullptr;
    std::vector<uint8_t> key_;  // retained so sign() can re-key every call (see sign())
public:
    HmacCtx() {
        mac_ = EVP_MAC_fetch(nullptr, "HMAC", nullptr);
        if (!mac_) throw std::runtime_error("HmacCtx: EVP_MAC_fetch failed");
        base_ = EVP_MAC_CTX_new(mac_);
        if (!base_) {
            EVP_MAC_free(mac_);
            mac_ = nullptr;
            throw std::runtime_error("HmacCtx: EVP_MAC_CTX_new failed");
        }
    }

    ~HmacCtx() {
        if (!key_.empty()) OPENSSL_cleanse(key_.data(), key_.size());
        if (base_) EVP_MAC_CTX_free(base_);
        if (mac_) EVP_MAC_free(mac_);
    }

    HmacCtx(const HmacCtx&) = delete;
    HmacCtx& operator=(const HmacCtx&) = delete;

    HmacCtx(HmacCtx&& o) noexcept
        : mac_(o.mac_), base_(o.base_), key_(std::move(o.key_)) {
        o.mac_ = nullptr;
        o.base_ = nullptr;
    }
    HmacCtx& operator=(HmacCtx&& o) noexcept {
        if (this != &o) {
            if (!key_.empty()) OPENSSL_cleanse(key_.data(), key_.size());
            if (base_) EVP_MAC_CTX_free(base_);
            if (mac_) EVP_MAC_free(mac_);
            mac_ = o.mac_; base_ = o.base_; key_ = std::move(o.key_);
            o.mac_ = nullptr; o.base_ = nullptr;
        }
        return *this;
    }

    /// Set key (call once, then sign() many times).
    void set_key(const uint8_t* key, size_t key_len) {
        key_.assign(key, key + key_len);
    }

    /// Sign data with the pre-set key.
    HmacSha256 sign(const uint8_t* data, size_t len) {
        // Re-key on every call. Reusing the key via EVP_MAC_init(ctx, NULL, ...)
        // is unreliable for HMAC before the OpenSSL 3.0.x fix (3.0.2 returns a
        // *wrong* MAC on the 2nd and later calls — the key is not retained after
        // EVP_MAC_final), so pass the key explicitly each time. The EVP_MAC_CTX
        // and fetched EVP_MAC are still reused, so this only re-runs key setup.
        OSSL_PARAM params[] = {
            OSSL_PARAM_construct_utf8_string("digest", const_cast<char*>("SHA256"), 0),
            OSSL_PARAM_construct_end()
        };
        if (!EVP_MAC_init(base_, key_.data(), key_.size(), params))
            throw std::runtime_error("HmacCtx::sign: EVP_MAC_init failed");
        if (!EVP_MAC_update(base_, data, len))
            throw std::runtime_error("HmacCtx::sign: EVP_MAC_update failed");
        HmacSha256 result;
        size_t out_len = 32;
        if (!EVP_MAC_final(base_, result.data(), &out_len, 32))
            throw std::runtime_error("HmacCtx::sign: EVP_MAC_final failed");
        return result;
    }
};

/// HMAC-SHA256 one-shot (convenience, creates context each time).
inline HmacSha256 hmac_sha256(const uint8_t* key, size_t key_len,
                               const uint8_t* data, size_t data_len) {
    HmacCtx ctx;
    ctx.set_key(key, key_len);
    return ctx.sign(data, data_len);
}

inline HmacSha256 hmac_sha256(std::string_view key, std::string_view data) {
    return hmac_sha256(
        reinterpret_cast<const uint8_t*>(key.data()), key.size(),
        reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

// ============================================================
// Base64url encode/decode (RFC 4648 §5, used by Polymarket HMAC auth)
// ============================================================

/// Base64url encode WITH padding (Polymarket API requires '=' padding).
/// Custom fast implementation — ~10ns for 32 bytes vs ~500ns with OpenSSL BIO.
inline std::string base64url_encode(const uint8_t* data, size_t len) {
    static constexpr char table[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    size_t i = 0;
    for (; i + 2 < len; i += 3) {
        uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                     (static_cast<uint32_t>(data[i+1]) << 8) |
                      static_cast<uint32_t>(data[i+2]);
        out.push_back(table[(v >> 18) & 0x3F]);
        out.push_back(table[(v >> 12) & 0x3F]);
        out.push_back(table[(v >> 6)  & 0x3F]);
        out.push_back(table[v & 0x3F]);
    }
    if (i < len) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < len) v |= static_cast<uint32_t>(data[i+1]) << 8;
        out.push_back(table[(v >> 18) & 0x3F]);
        out.push_back(table[(v >> 12) & 0x3F]);
        if (i + 1 < len) out.push_back(table[(v >> 6) & 0x3F]);
        else out.push_back('=');
        out.push_back('=');
    }
    return out;
}

inline std::string base64url_encode(const HmacSha256& h) {
    return base64url_encode(h.data(), h.size());
}

/// Base64url decode.
inline std::string base64url_decode(std::string_view input) {
    // Convert from base64url to standard base64
    std::string b64(input);
    for (auto& c : b64) {
        if (c == '-') c = '+';
        else if (c == '_') c = '/';
    }
    // Add padding
    while (b64.size() % 4 != 0) b64 += '=';

    // Decode via OpenSSL
    BIO* mem = BIO_new_mem_buf(b64.data(), static_cast<int>(b64.size()));
    if (!mem) return {};
    BIO* b64f = BIO_new(BIO_f_base64());
    if (!b64f) { BIO_free(mem); return {}; }
    BIO* bio = BIO_push(b64f, mem);
    BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);

    std::string result(b64.size(), '\0');
    int decoded_len = BIO_read(bio, result.data(), static_cast<int>(result.size()));
    BIO_free_all(bio);

    if (decoded_len > 0)
        result.resize(static_cast<size_t>(decoded_len));
    else
        result.clear();
    return result;
}

/// Polymarket HMAC auth: HMAC-SHA256(base64url_decode(secret), message) → base64url
/// Message format: "{timestamp}{method}{path}{body}"
inline std::string poly_hmac_sign(std::string_view secret_b64url,
                                   std::string_view message) {
    auto key = base64url_decode(secret_b64url);
    auto mac = hmac_sha256(
        reinterpret_cast<const uint8_t*>(key.data()), key.size(),
        reinterpret_cast<const uint8_t*>(message.data()), message.size());
    // Zero decoded key material before destruction
    OPENSSL_cleanse(key.data(), key.size());
    return base64url_encode(mac);
}

} // namespace polymarket
