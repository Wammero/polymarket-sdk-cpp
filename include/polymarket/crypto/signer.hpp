#pragma once

// secp256k1 ECDSA signer — signs EIP-712 hashes and derives Ethereum addresses.
// Uses bitcoin-core/libsecp256k1 with recovery module.
// Private key is zeroed on destruction and move for security.

#include <polymarket/crypto/keccak256.hpp>
#include <openssl/crypto.h>
#include <secp256k1.h>
#include <secp256k1_recovery.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

namespace polymarket {

/// 65-byte Ethereum signature (r[32] + s[32] + v[1]).
using Signature65 = std::array<uint8_t, 65>;

/// 20-byte Ethereum address.
using Address20 = std::array<uint8_t, 20>;

/// secp256k1 signer — sign messages and derive addresses from private keys.
/// Thread-safe: each Signer holds its own secp256k1_context.
class Signer {
public:
    /// Construct from 32-byte private key (hex with or without 0x).
    /// Throws std::invalid_argument if the key is invalid.
    explicit Signer(std::string_view private_key_hex) {
        ctx_ = secp256k1_context_create(SECP256K1_CONTEXT_SIGN);
        if (!ctx_) throw std::runtime_error("Signer: secp256k1_context_create failed");
        // Randomize context for side-channel resistance
        uint8_t seed[32];
        std::random_device rd;
        for (int i = 0; i < 8; ++i) {
            uint32_t r = rd();
            std::memcpy(seed + i * 4, &r, 4);
        }
        if (!secp256k1_context_randomize(ctx_, seed)) {} // best-effort
        OPENSSL_cleanse(seed, 32);
        auto key = from_hex(private_key_hex);
        std::memcpy(privkey_.data(), key.data(), 32);
        OPENSSL_cleanse(key.data(), 32); // zero stack copy of private key

        // Derive public key and address
        secp256k1_pubkey pubkey;
        if (!secp256k1_ec_pubkey_create(ctx_, &pubkey, privkey_.data())) {
            secp256k1_context_destroy(ctx_);
            ctx_ = nullptr;
            OPENSSL_cleanse(privkey_.data(), 32);
            throw std::invalid_argument("Signer: invalid private key");
        }

        // Serialize uncompressed (65 bytes: 04 || x || y)
        uint8_t pub_serialized[65];
        size_t pub_len = 65;
        secp256k1_ec_pubkey_serialize(ctx_, pub_serialized, &pub_len,
                                       &pubkey, SECP256K1_EC_UNCOMPRESSED);

        // Address = keccak256(pubkey[1:])[12:]
        auto hash = keccak256(pub_serialized + 1, 64);
        std::memcpy(address_.data(), hash.data() + 12, 20);
    }

    ~Signer() {
        if (ctx_) secp256k1_context_destroy(ctx_);
        OPENSSL_cleanse(privkey_.data(), 32);
    }

    Signer(const Signer&) = delete;
    Signer& operator=(const Signer&) = delete;

    Signer(Signer&& o) noexcept
        : ctx_(o.ctx_), privkey_(o.privkey_), address_(o.address_) {
        o.ctx_ = nullptr;
        OPENSSL_cleanse(o.privkey_.data(), 32);
    }

    Signer& operator=(Signer&& o) noexcept {
        if (this != &o) {
            if (ctx_) secp256k1_context_destroy(ctx_);
            OPENSSL_cleanse(privkey_.data(), 32);
            ctx_ = o.ctx_;
            privkey_ = o.privkey_;
            address_ = o.address_;
            o.ctx_ = nullptr;
            OPENSSL_cleanse(o.privkey_.data(), 32);
        }
        return *this;
    }

    /// Sign a 32-byte hash with EIP-191/EIP-712 recovery (v = 27 or 28).
    /// Returns 65-byte signature: r(32) || s(32) || v(1).
    /// Throws on failure.
    Signature65 sign(const Hash256& hash) const {
        if (!ctx_) throw std::runtime_error("Signer::sign: signer not initialized");
        secp256k1_ecdsa_recoverable_signature sig;
        if (!secp256k1_ecdsa_sign_recoverable(ctx_, &sig, hash.data(), privkey_.data(),
                                               nullptr, nullptr))
            throw std::runtime_error("Signer::sign: secp256k1_ecdsa_sign_recoverable failed");

        Signature65 result;
        int recid = 0;
        secp256k1_ecdsa_recoverable_signature_serialize_compact(
            ctx_, result.data(), &recid, &sig);
        result[64] = static_cast<uint8_t>(recid + 27); // Ethereum v = recovery_id + 27

        return result;
    }

    /// Sign and return as 0x-prefixed hex string (130 hex chars + 0x).
    std::string sign_hex(const Hash256& hash) const {
        auto sig = sign(hash);
        return "0x" + bytes_to_hex(sig.data(), 65);
    }

    /// Get Ethereum address (20 bytes, derived from public key).
    const Address20& address() const noexcept { return address_; }

    /// Get address as 0x-prefixed checksummed hex string.
    std::string address_hex() const {
        std::string hex = bytes_to_hex(address_.data(), 20);
        // EIP-55 checksum
        auto hash = keccak256(hex);
        for (size_t i = 0; i < 40; ++i) {
            uint8_t nibble = (hash[i / 2] >> ((i % 2 == 0) ? 4 : 0)) & 0xF;
            if (nibble >= 8 && hex[i] >= 'a' && hex[i] <= 'f')
                hex[i] = static_cast<char>(hex[i] - 32); // to uppercase
        }
        return "0x" + hex;
    }

private:
    static std::string bytes_to_hex(const uint8_t* data, size_t len) {
        static constexpr char hex[] = "0123456789abcdef";
        std::string out(len * 2, '\0');
        for (size_t i = 0; i < len; ++i) {
            out[i * 2]     = hex[data[i] >> 4];
            out[i * 2 + 1] = hex[data[i] & 0xF];
        }
        return out;
    }

    secp256k1_context* ctx_ = nullptr;
    std::array<uint8_t, 32> privkey_{};
    Address20 address_{};
};

} // namespace polymarket
