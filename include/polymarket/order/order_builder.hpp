#pragma once

// Order building: Decimal arithmetic, EIP-712 struct hashing, and signing.
//
// Decimal uses int64+scale (no floating point). Matches Rust's rust_decimal exactly.
// Example: "0.56" → {mantissa=56, scale=2}. Multiply: 56*2104=117824, scale=2+2=4.
// Truncation (not rounding) to USDC 6 decimals: 11782400.
//
// Order struct hash uses manual uint256 encoding for token IDs (up to 78 digits).
// Signing uses EIP-712 with chain-specific exchange contract address.

#include <polymarket/config.hpp>
#include <polymarket/crypto/keccak256.hpp>
#include <polymarket/crypto/signer.hpp>
#include <polymarket/crypto/eip712.hpp>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

namespace polymarket {

struct Decimal {
    int64_t mantissa = 0;
    uint32_t scale = 0; // number of decimal places

    static Decimal from_str(std::string_view s) {
        if (s.empty()) throw std::invalid_argument("Decimal::from_str: empty input");
        Decimal d;
        auto dot = s.find('.');
        if (dot == std::string_view::npos) {
            auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), d.mantissa);
            if (ec != std::errc{} || ptr != s.data() + s.size())
                throw std::invalid_argument("Decimal::from_str: invalid number");
            d.scale = 0;
        } else {
            // Parse integer part + fractional part as one integer
            std::string digits;
            digits.reserve(s.size());
            digits.append(s.data(), dot);
            digits.append(s.data() + dot + 1, s.size() - dot - 1);
            auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), d.mantissa);
            if (ec != std::errc{} || ptr != digits.data() + digits.size())
                throw std::invalid_argument("Decimal::from_str: invalid number");
            d.scale = static_cast<uint32_t>(s.size() - dot - 1);
        }
        if (d.mantissa < 0)
            throw std::invalid_argument("Decimal::from_str: negative value not allowed");
        return d;
    }

    Decimal operator*(Decimal other) const {
        // Use __int128 to detect overflow on large amounts
        __int128 product = static_cast<__int128>(mantissa) * other.mantissa;
        if (product > INT64_MAX || product < INT64_MIN)
            throw std::overflow_error("Decimal::operator*: result overflows int64");
        return {static_cast<int64_t>(product), scale + other.scale};
    }

    /// Truncate to target_scale decimal places (NOT round).
    Decimal trunc(uint32_t target_scale) const {
        static constexpr int64_t pow10[] = {
            1LL, 10LL, 100LL, 1000LL, 10000LL, 100000LL, 1000000LL,
            10000000LL, 100000000LL, 1000000000LL, 10000000000LL,
            100000000000LL, 1000000000000LL, 10000000000000LL,
            100000000000000LL, 1000000000000000LL, 10000000000000000LL,
            100000000000000000LL, 1000000000000000000LL, // 18 zeros = max for int64
        };
        constexpr uint32_t max_exp = sizeof(pow10) / sizeof(pow10[0]) - 1;
        if (scale == target_scale) return *this;
        if (scale < target_scale) {
            uint32_t diff = target_scale - scale;
            if (diff > max_exp) return {0, target_scale};
            // Use __int128 to detect overflow, same as operator*
            __int128 wide = static_cast<__int128>(mantissa) * pow10[diff];
            if (wide > INT64_MAX || wide < INT64_MIN)
                throw std::overflow_error("Decimal::trunc: result overflows int64");
            return {static_cast<int64_t>(wide), target_scale};
        }
        uint32_t diff = scale - target_scale;
        if (diff > max_exp) return {0, target_scale};
        return {mantissa / pow10[diff], target_scale};
    }

    /// Convert to USDC integer (6 decimal places).
    int64_t to_usdc() const { return trunc(USDC_DECIMALS).mantissa; }
};

// ============================================================
// Order types
// ============================================================

// OrderType and SignatureType defined in types/enums.hpp

struct Order {
    uint64_t    salt;
    Address20   maker;
    Address20   signer_addr;
    Address20   taker; // Address::ZERO for limit orders
    std::string token_id;
    int64_t     maker_amount;
    int64_t     taker_amount;
    uint64_t    expiration = 0;
    uint64_t    nonce = 0;
    uint64_t    fee_rate_bps = 0;
    uint8_t     side;           // 0=Buy, 1=Sell
    uint8_t     signature_type; // 0=EOA, 1=Poly, 2=GnosisSafe
};

struct SignedOrder {
    Order       order;
    std::string signature; // 0x-prefixed hex
    OrderType   order_type;
    std::string owner;     // API key UUID
};

// ============================================================
// V2 Order (CTF Exchange v2 — pUSD, EIP-712 domain version "2")
// ============================================================
// `taker` and `expiration` ride the wire JSON but are NOT in the signed hash.

using Bytes32 = std::array<uint8_t, 32>;

struct OrderV2 {
    uint64_t    salt;
    Address20   maker;
    Address20   signer_addr;
    std::string token_id;
    int64_t     maker_amount;
    int64_t     taker_amount;
    uint8_t     side;
    uint8_t     signature_type;
    uint64_t    timestamp;
    Bytes32     metadata{};
    Bytes32     builder{};

    Address20   taker{};
    uint64_t    expiration = 0;
};

struct SignedOrderV2 {
    OrderV2     order;
    std::string signature;
    OrderType   order_type;
    std::string owner;

    bool        defer_exec = false;
    bool        post_only  = false;
};

// ============================================================
// Salt generation (matches Rust SDK)
// ============================================================

inline uint64_t generate_salt() {
    // Use OS CSPRNG for unpredictable salt (prevents front-running/replay).
    // Mask to 53 bits for JavaScript Number.MAX_SAFE_INTEGER parity.
    thread_local std::random_device rd;
    uint64_t hi = rd();
    uint64_t lo = rd();
    return ((hi << 32) | lo) & ((1ULL << 53) - 1);
}

// ============================================================
// Order builder
// ============================================================

/// Build a limit order with exact decimal arithmetic.
/// tick_size: "0.1", "0.01", "0.001", "0.0001"
inline Order build_limit_order(
        const Signer& signer,
        const std::string& token_id,
        std::string_view price_str,
        std::string_view size_str,
        Side side,
        std::string_view tick_size_str,
        uint64_t fee_rate_bps = 0,
        uint64_t nonce = 0,
        SignatureType sig_type = SignatureType::EOA,
        const Address20* funder = nullptr) {

    auto price = Decimal::from_str(price_str);
    auto size = Decimal::from_str(size_str);
    auto tick = Decimal::from_str(tick_size_str);

    // Truncate size to lot precision (2 decimal places)
    size = size.trunc(LOT_SIZE_SCALE);

    // decimals = tick_size scale (0.01 → 2, 0.001 → 3)
    uint32_t decimals = tick.scale;
    uint32_t trunc_scale = decimals + LOT_SIZE_SCALE;

    auto product = (size * price).trunc(trunc_scale);

    int64_t maker_amount, taker_amount;
    if (side == Side::Buy) {
        maker_amount = product.to_usdc(); // USDC spent
        taker_amount = size.to_usdc();     // shares received
    } else {
        maker_amount = size.to_usdc();     // shares given
        taker_amount = product.to_usdc();  // USDC received
    }

    Address20 taker_addr{}; // zero address for limit orders

    return Order{
        .salt = generate_salt(),
        .maker = funder ? *funder : signer.address(),
        .signer_addr = signer.address(),
        .taker = taker_addr,
        .token_id = token_id,
        .maker_amount = maker_amount,
        .taker_amount = taker_amount,
        .expiration = 0,
        .nonce = nonce,
        .fee_rate_bps = fee_rate_bps,
        .side = static_cast<uint8_t>(side),
        .signature_type = static_cast<uint8_t>(sig_type),
    };
}

// ============================================================
// EIP-712 Order signing
// ============================================================

/// Hash an Order for EIP-712 signing.
inline Hash256 order_struct_hash(const Order& o) {
    // Order type hash
    auto type_hash = keccak256(
        "Order(uint256 salt,address maker,address signer,address taker,"
        "uint256 tokenId,uint256 makerAmount,uint256 takerAmount,"
        "uint256 expiration,uint256 nonce,uint256 feeRateBps,"
        "uint8 side,uint8 signatureType)");

    // type_hash + 12 fields = 13 * 32 = 416 bytes
    uint8_t buf[13 * 32];
    std::memset(buf, 0, sizeof(buf));
    std::memcpy(buf, type_hash.data(), 32);

    // Encode uint64 as 32-byte big-endian (ABI uint256)
    auto enc_u64 = [](uint8_t* dst, uint64_t v) {
        std::memset(dst, 0, 32);
        for (int i = 0; i < 8; ++i)
            dst[31 - i] = static_cast<uint8_t>(v >> (i * 8));
    };

    // Encode address as 32-byte left-padded
    auto enc_addr = [](uint8_t* dst, const Address20& a) {
        std::memset(dst, 0, 32);
        std::memcpy(dst + 12, a.data(), 20);
    };

    // Encode uint8 as 32-byte (value in last byte)
    auto enc_u8 = [](uint8_t* dst, uint8_t v) {
        std::memset(dst, 0, 32);
        dst[31] = v;
    };

    // Encode decimal string token_id as uint256 big-endian.
    // Token IDs can be up to 78 digits (~256 bits) — __int128 overflows.
    // Use manual big-number multiplication in 32 bytes.
    auto enc_uint256_str = [](uint8_t* dst, const std::string& s) {
        std::memset(dst, 0, 32);
        for (char c : s) {
            if (c < '0' || c > '9')
                throw std::invalid_argument("enc_uint256_str: non-digit in token_id");
            // multiply dst by 10
            uint16_t carry = 0;
            for (int i = 31; i >= 0; --i) {
                uint16_t v = static_cast<uint16_t>(dst[i]) * 10 + carry;
                dst[i] = static_cast<uint8_t>(v & 0xFF);
                carry = v >> 8;
            }
            // add digit
            uint16_t add = static_cast<uint16_t>(c - '0');
            for (int i = 31; i >= 0 && add > 0; --i) {
                uint16_t v = static_cast<uint16_t>(dst[i]) + add;
                dst[i] = static_cast<uint8_t>(v & 0xFF);
                add = v >> 8;
            }
        }
    };

    // Validate amounts are non-negative before encoding as uint256
    if (o.maker_amount < 0 || o.taker_amount < 0)
        throw std::invalid_argument("order_struct_hash: negative maker/taker amount");

    // Slots: [0]=typeHash, [1..12]=fields
    enc_u64      (buf + 1*32, o.salt);
    enc_addr     (buf + 2*32, o.maker);
    enc_addr     (buf + 3*32, o.signer_addr);
    enc_addr     (buf + 4*32, o.taker);
    enc_uint256_str(buf + 5*32, o.token_id);
    enc_u64      (buf + 6*32, static_cast<uint64_t>(o.maker_amount));
    enc_u64      (buf + 7*32, static_cast<uint64_t>(o.taker_amount));
    enc_u64      (buf + 8*32, o.expiration);
    enc_u64      (buf + 9*32, o.nonce);
    enc_u64      (buf + 10*32, o.fee_rate_bps);
    enc_u8       (buf + 11*32, o.side);
    enc_u8       (buf + 12*32, o.signature_type);

    return keccak256(buf, 13 * 32);
}

/// Sign an order with EIP-712 (returns 0x-prefixed signature hex).
inline std::string sign_order(const Signer& signer,
                               const Order& order,
                               uint64_t chain_id,
                               bool neg_risk) {
    auto cfg = contract_config(static_cast<ChainId>(chain_id), neg_risk);
    if (cfg.exchange.empty())
        throw std::invalid_argument("sign_order: unsupported chain_id " + std::to_string(chain_id));

    // Convert hex address "0x..." to 20 bytes for EIP-712 domain
    auto exchange_hash = from_hex(std::string_view(cfg.exchange.data(), cfg.exchange.size()));
    // from_hex writes into 32-byte Hash256, address is first 20 bytes
    uint8_t exchange_addr[20];
    std::memcpy(exchange_addr, exchange_hash.data(), 20);

    auto domain_sep = eip712_domain_separator(
        ORDER_PROTOCOL_NAME, ORDER_PROTOCOL_VERSION,
        chain_id, exchange_addr);

    auto struct_hash = order_struct_hash(order);
    auto hash = eip712_hash(domain_sep, struct_hash);
    return signer.sign_hex(hash);
}

// ============================================================
// V2 Order signing
// ============================================================

inline Hash256 order_struct_hash_v2(const OrderV2& o) {
    auto type_hash = keccak256(
        "Order(uint256 salt,address maker,address signer,uint256 tokenId,"
        "uint256 makerAmount,uint256 takerAmount,uint8 side,uint8 signatureType,"
        "uint256 timestamp,bytes32 metadata,bytes32 builder)");

    uint8_t buf[12 * 32];
    std::memset(buf, 0, sizeof(buf));
    std::memcpy(buf, type_hash.data(), 32);

    auto enc_u64 = [](uint8_t* dst, uint64_t v) {
        std::memset(dst, 0, 32);
        for (int i = 0; i < 8; ++i)
            dst[31 - i] = static_cast<uint8_t>(v >> (i * 8));
    };
    auto enc_addr = [](uint8_t* dst, const Address20& a) {
        std::memset(dst, 0, 32);
        std::memcpy(dst + 12, a.data(), 20);
    };
    auto enc_u8 = [](uint8_t* dst, uint8_t v) {
        std::memset(dst, 0, 32);
        dst[31] = v;
    };
    auto enc_bytes32 = [](uint8_t* dst, const Bytes32& v) {
        std::memcpy(dst, v.data(), 32);
    };
    auto enc_uint256_str = [](uint8_t* dst, const std::string& s) {
        std::memset(dst, 0, 32);
        for (char c : s) {
            if (c < '0' || c > '9')
                throw std::invalid_argument("enc_uint256_str: non-digit in token_id");
            uint16_t carry = 0;
            for (int i = 31; i >= 0; --i) {
                uint16_t v = static_cast<uint16_t>(dst[i]) * 10 + carry;
                dst[i] = static_cast<uint8_t>(v & 0xFF);
                carry = v >> 8;
            }
            uint16_t add = static_cast<uint16_t>(c - '0');
            for (int i = 31; i >= 0 && add > 0; --i) {
                uint16_t v = static_cast<uint16_t>(dst[i]) + add;
                dst[i] = static_cast<uint8_t>(v & 0xFF);
                add = v >> 8;
            }
        }
    };

    if (o.maker_amount < 0 || o.taker_amount < 0)
        throw std::invalid_argument("order_struct_hash_v2: negative maker/taker amount");

    enc_u64        (buf + 1*32,  o.salt);
    enc_addr       (buf + 2*32,  o.maker);
    enc_addr       (buf + 3*32,  o.signer_addr);
    enc_uint256_str(buf + 4*32,  o.token_id);
    enc_u64        (buf + 5*32,  static_cast<uint64_t>(o.maker_amount));
    enc_u64        (buf + 6*32,  static_cast<uint64_t>(o.taker_amount));
    enc_u8         (buf + 7*32,  o.side);
    enc_u8         (buf + 8*32,  o.signature_type);
    enc_u64        (buf + 9*32,  o.timestamp);
    enc_bytes32    (buf + 10*32, o.metadata);
    enc_bytes32    (buf + 11*32, o.builder);

    return keccak256(buf, 12 * 32);
}

inline std::string sign_order_v2(const Signer& signer,
                                  const OrderV2& order,
                                  uint64_t chain_id,
                                  bool neg_risk) {
    auto cfg = contract_config_v2(static_cast<ChainId>(chain_id), neg_risk);
    if (cfg.exchange.empty())
        throw std::invalid_argument("sign_order_v2: unsupported chain_id " + std::to_string(chain_id));

    auto exchange_hash = from_hex(std::string_view(cfg.exchange.data(), cfg.exchange.size()));
    uint8_t exchange_addr[20];
    std::memcpy(exchange_addr, exchange_hash.data(), 20);

    auto domain_sep = eip712_domain_separator(
        ORDER_PROTOCOL_NAME, ORDER_PROTOCOL_VERSION_V2,
        chain_id, exchange_addr);

    auto struct_hash = order_struct_hash_v2(order);
    auto hash = eip712_hash(domain_sep, struct_hash);
    return signer.sign_hex(hash);
}

inline OrderV2 build_limit_order_v2(
        const Signer& signer,
        const std::string& token_id,
        std::string_view price_str,
        std::string_view size_str,
        Side side,
        std::string_view tick_size_str,
        SignatureType sig_type = SignatureType::EOA,
        const Address20* funder = nullptr,
        const Bytes32* builder_code = nullptr,
        const Bytes32* metadata = nullptr) {

    auto price = Decimal::from_str(price_str);
    auto size = Decimal::from_str(size_str);
    auto tick = Decimal::from_str(tick_size_str);

    size = size.trunc(LOT_SIZE_SCALE);
    uint32_t decimals = tick.scale;
    uint32_t trunc_scale = decimals + LOT_SIZE_SCALE;
    auto product = (size * price).trunc(trunc_scale);

    int64_t maker_amount, taker_amount;
    if (side == Side::Buy) {
        maker_amount = product.to_usdc();
        taker_amount = size.to_usdc();
    } else {
        maker_amount = size.to_usdc();
        taker_amount = product.to_usdc();
    }

    uint64_t ts = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());

    OrderV2 o{
        .salt = generate_salt(),
        .maker = funder ? *funder : signer.address(),
        .signer_addr = signer.address(),
        .token_id = token_id,
        .maker_amount = maker_amount,
        .taker_amount = taker_amount,
        .side = static_cast<uint8_t>(side),
        .signature_type = static_cast<uint8_t>(sig_type),
        .timestamp = ts,
    };
    if (builder_code) o.builder = *builder_code;
    if (metadata)     o.metadata = *metadata;
    return o;
}

} // namespace polymarket
