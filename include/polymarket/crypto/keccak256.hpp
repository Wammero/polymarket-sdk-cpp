#pragma once

// Keccak-256 hashing — Ethereum's hash function (NOT SHA-3, different padding).
// Uses ethash/chfast with BMI2 runtime detection.
// Used by EIP-712 signing, address derivation, and struct hashing.

#include <ethash/keccak.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>

namespace polymarket {

using Hash256 = std::array<uint8_t, 32>;

/// Keccak-256 hash of arbitrary data.
inline Hash256 keccak256(const uint8_t* data, size_t size) {
    auto h = ethash_keccak256(data, size);
    Hash256 result;
    std::memcpy(result.data(), h.bytes, 32);
    return result;
}

inline Hash256 keccak256(std::string_view sv) {
    return keccak256(reinterpret_cast<const uint8_t*>(sv.data()), sv.size());
}

/// Keccak-256 of exactly 32 bytes (optimized fast path).
inline Hash256 keccak256_32(const uint8_t* data) {
    auto h = ethash_keccak256_32(data);
    Hash256 result;
    std::memcpy(result.data(), h.bytes, 32);
    return result;
}

/// Keccak-256 for EIP-712 encodeType: keccak256("\x19\x01" || domainSep || structHash)
inline Hash256 keccak256_eip712(const Hash256& domain_sep, const Hash256& struct_hash) {
    uint8_t buf[66];
    buf[0] = 0x19;
    buf[1] = 0x01;
    std::memcpy(buf + 2, domain_sep.data(), 32);
    std::memcpy(buf + 34, struct_hash.data(), 32);
    return keccak256(buf, 66);
}

/// Convert Hash256 to hex string (lowercase, no 0x prefix).
inline std::string to_hex(const Hash256& h) {
    static constexpr char hex[] = "0123456789abcdef";
    std::string out(64, '\0');
    for (size_t i = 0; i < 32; ++i) {
        out[i * 2]     = hex[h[i] >> 4];
        out[i * 2 + 1] = hex[h[i] & 0xF];
    }
    return out;
}

/// Convert Hash256 to 0x-prefixed hex string.
inline std::string to_hex_0x(const Hash256& h) {
    return "0x" + to_hex(h);
}

/// Parse hex string (with or without 0x) into Hash256.
/// Short input is zero-padded on the right. Handles up to 32 bytes (64 hex chars).
inline Hash256 from_hex(std::string_view hex) {
    if (hex.starts_with("0x") || hex.starts_with("0X"))
        hex.remove_prefix(2);
    Hash256 result{};
    auto nibble = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
        throw std::invalid_argument("from_hex: invalid hex character");
    };
    // Process pairs of hex chars
    size_t pairs = hex.size() / 2;
    if (pairs > 32) pairs = 32;
    for (size_t i = 0; i < pairs; ++i)
        result[i] = static_cast<uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    // Handle odd trailing nibble
    if (hex.size() % 2 == 1 && pairs < 32)
        result[pairs] = static_cast<uint8_t>(nibble(hex[pairs * 2]) << 4);
    return result;
}

} // namespace polymarket
