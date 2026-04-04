#pragma once

// L1 Auth — EIP-712 wallet signature for obtaining API credentials.
// Used once to register with the CLOB API. Signs a ClobAuth struct
// with your private key to prove wallet ownership.

#include <polymarket/config.hpp>
#include <polymarket/crypto/eip712.hpp>
#include <polymarket/crypto/signer.hpp>
#include <string>
#include <unordered_map>

namespace polymarket {

/// L1 Auth headers for CLOB API (EIP-712 wallet signature).
/// Used once to derive API credentials.
struct L1Headers {
    std::string poly_address;
    std::string poly_signature;
    std::string poly_timestamp;
    std::string poly_nonce;

    std::unordered_map<std::string, std::string> to_map() const {
        return {
            {"POLY_ADDRESS", poly_address},
            {"POLY_SIGNATURE", poly_signature},
            {"POLY_TIMESTAMP", poly_timestamp},
            {"POLY_NONCE", poly_nonce},
        };
    }
};

/// Generate L1 auth headers (EIP-712 ClobAuth signing).
inline L1Headers l1_auth_headers(const Signer& signer,
                                  uint64_t chain_id,
                                  uint64_t nonce,
                                  const std::string& timestamp) {
    auto domain_sep = eip712_domain_separator(
        AUTH_DOMAIN_NAME, AUTH_DOMAIN_VERSION, chain_id);

    auto struct_hash = clob_auth_struct_hash(
        signer.address().data(), timestamp, nonce,
        AUTH_MESSAGE);

    auto hash = eip712_hash(domain_sep, struct_hash);
    auto sig = signer.sign_hex(hash);

    return {
        .poly_address = signer.address_hex(),
        .poly_signature = sig,
        .poly_timestamp = timestamp,
        .poly_nonce = std::to_string(nonce),
    };
}

} // namespace polymarket
