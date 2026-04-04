#pragma once

// EIP-712 typed data hashing — Ethereum's standard for signing structured data.
// Used for L1 wallet auth (ClobAuth) and order signing (Order struct).
// All hashing is Keccak-256. Domain separators include chain ID and contract address.

#include <polymarket/crypto/keccak256.hpp>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace polymarket {

/// ABI-encode a uint256 (32 bytes, big-endian, left-padded).
inline Hash256 abi_encode_uint256(uint64_t value) {
    Hash256 result{};
    // Big-endian in last 8 bytes
    for (int i = 7; i >= 0; --i) {
        result[24 + (7 - i)] = static_cast<uint8_t>(value >> (i * 8));
    }
    return result;
}

/// ABI-encode an address (20 bytes, left-padded to 32).
inline Hash256 abi_encode_address(const uint8_t* addr20) {
    Hash256 result{};
    std::memcpy(result.data() + 12, addr20, 20);
    return result;
}

/// ABI-encode a string → keccak256(string).
inline Hash256 abi_encode_string(std::string_view s) {
    return keccak256(s);
}

// ============================================================
// EIP-712 Domain Separator
// ============================================================

/// Compute EIP-712 domain separator.
/// domainSeparator = keccak256(
///   keccak256("EIP712Domain(string name,string version,uint256 chainId)") ||
///   keccak256(name) || keccak256(version) || abi_encode(chainId)
/// )
inline Hash256 eip712_domain_separator(std::string_view name,
                                        std::string_view version,
                                        uint64_t chain_id) {
    // Type hash
    auto type_hash = keccak256("EIP712Domain(string name,string version,uint256 chainId)");
    auto name_hash = keccak256(name);
    auto version_hash = keccak256(version);
    auto chain_enc = abi_encode_uint256(chain_id);

    // Concatenate and hash: typeHash || nameHash || versionHash || chainId
    uint8_t buf[128]; // 4 * 32
    std::memcpy(buf, type_hash.data(), 32);
    std::memcpy(buf + 32, name_hash.data(), 32);
    std::memcpy(buf + 64, version_hash.data(), 32);
    std::memcpy(buf + 96, chain_enc.data(), 32);
    return keccak256(buf, 128);
}

/// EIP-712 domain separator WITH verifyingContract.
inline Hash256 eip712_domain_separator(std::string_view name,
                                        std::string_view version,
                                        uint64_t chain_id,
                                        const uint8_t* contract_addr20) {
    auto type_hash = keccak256(
        "EIP712Domain(string name,string version,uint256 chainId,address verifyingContract)");
    auto name_hash = keccak256(name);
    auto version_hash = keccak256(version);
    auto chain_enc = abi_encode_uint256(chain_id);
    auto addr_enc = abi_encode_address(contract_addr20);

    uint8_t buf[160]; // 5 * 32
    std::memcpy(buf, type_hash.data(), 32);
    std::memcpy(buf + 32, name_hash.data(), 32);
    std::memcpy(buf + 64, version_hash.data(), 32);
    std::memcpy(buf + 96, chain_enc.data(), 32);
    std::memcpy(buf + 128, addr_enc.data(), 32);
    return keccak256(buf, 160);
}

/// Final EIP-712 hash: keccak256("\x19\x01" || domainSeparator || structHash)
inline Hash256 eip712_hash(const Hash256& domain_separator,
                            const Hash256& struct_hash) {
    return keccak256_eip712(domain_separator, struct_hash);
}

// ============================================================
// ClobAuth EIP-712 (L1 authentication)
// ============================================================

/// ClobAuth struct hash for L1 authentication.
/// struct ClobAuth {
///   address address;
///   string  timestamp;
///   uint256 nonce;
///   string  message;
/// }
inline Hash256 clob_auth_struct_hash(const uint8_t* address20,
                                      std::string_view timestamp,
                                      uint64_t nonce,
                                      std::string_view message) {
    auto type_hash = keccak256(
        "ClobAuth(address address,string timestamp,uint256 nonce,string message)");
    auto addr_enc = abi_encode_address(address20);
    auto ts_hash = keccak256(timestamp);
    auto nonce_enc = abi_encode_uint256(nonce);
    auto msg_hash = keccak256(message);

    uint8_t buf[160]; // 5 * 32
    std::memcpy(buf, type_hash.data(), 32);
    std::memcpy(buf + 32, addr_enc.data(), 32);
    std::memcpy(buf + 64, ts_hash.data(), 32);
    std::memcpy(buf + 96, nonce_enc.data(), 32);
    std::memcpy(buf + 128, msg_hash.data(), 32);
    return keccak256(buf, 160);
}

} // namespace polymarket
