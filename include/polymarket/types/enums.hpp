#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace polymarket {

// On-chain side (uint8 in EIP-712 Order struct)
// Rust: #[repr(u8)], serde rename_all = "UPPERCASE"
enum class Side : uint8_t {
    Buy  = 0,
    Sell = 1,
};

// Rust: variants GTC/FOK(default)/GTD/FAK + Unknown(String)
enum class OrderType {
    GTC,  // Good Til Cancelled
    GTD,  // Good Til Date
    FOK,  // Fill or Kill
    FAK,  // Fill and Kill (IOC)
};

// Rust: #[repr(u8)], serialized as integer
enum class SignatureType : uint8_t {
    EOA            = 0,
    PolyProxy      = 1,
    PolyGnosisSafe = 2,
    Poly1271       = 3, // EIP-1271 (V2 orders only)
};

// Rust: custom Deserialize from Decimal
enum class TickSize {
    Tenth,          // 0.1
    Hundredth,      // 0.01
    Thousandth,     // 0.001
    TenThousandth,  // 0.0001
};

enum class ChainId : uint64_t {
    Polygon = 137,
    Amoy    = 80002,
};

// Rust: rename_all = "UPPERCASE", default = Collateral
enum class AssetType {
    Collateral,
    Conditional,
};

// Rust: rename_all = "UPPERCASE" + Unknown(String)
enum class OrderStatus {
    Live,
    Matched,
    Canceled,
    Delayed,
    Unmatched,
};

// Rust: rename_all = "UPPERCASE" + Unknown(String)
enum class TradeStatus {
    Matched,
    Mined,
    Confirmed,
    Retrying,
    Failed,
};

// Rust: rename_all = "UPPERCASE"
enum class TraderSide {
    Taker,
    Maker,
};

// Rust: explicit serde(rename) per variant. OneMinute present.
enum class PriceHistoryInterval {
    OneMinute,
    OneHour,
    SixHours,
    OneDay,
    OneWeek,
    Max,
};

// --- to_string (serialize) ---

inline const char* to_string(Side s) {
    return s == Side::Buy ? "BUY" : "SELL";
}

inline const char* to_string(OrderType t) {
    switch (t) {
        case OrderType::GTC: return "GTC";
        case OrderType::GTD: return "GTD";
        case OrderType::FOK: return "FOK";
        case OrderType::FAK: return "FAK";
    }
    return "GTC";
}

inline const char* to_string(SignatureType t) {
    switch (t) {
        case SignatureType::EOA:            return "EOA";
        case SignatureType::PolyProxy:      return "POLY_PROXY";
        case SignatureType::PolyGnosisSafe: return "POLY_GNOSIS_SAFE";
        case SignatureType::Poly1271:       return "POLY_1271";
    }
    return "EOA";
}

inline const char* to_string(AssetType t) {
    return t == AssetType::Collateral ? "COLLATERAL" : "CONDITIONAL";
}

inline const char* to_string(OrderStatus s) {
    switch (s) {
        case OrderStatus::Live:      return "LIVE";
        case OrderStatus::Matched:   return "MATCHED";
        case OrderStatus::Canceled:  return "CANCELED";
        case OrderStatus::Delayed:   return "DELAYED";
        case OrderStatus::Unmatched: return "UNMATCHED";
    }
    return "LIVE";
}

inline const char* to_string(TradeStatus s) {
    switch (s) {
        case TradeStatus::Matched:   return "MATCHED";
        case TradeStatus::Mined:     return "MINED";
        case TradeStatus::Confirmed: return "CONFIRMED";
        case TradeStatus::Retrying:  return "RETRYING";
        case TradeStatus::Failed:    return "FAILED";
    }
    return "MATCHED";
}

inline const char* to_string(TraderSide s) {
    return s == TraderSide::Taker ? "TAKER" : "MAKER";
}

inline const char* to_string(PriceHistoryInterval i) {
    switch (i) {
        case PriceHistoryInterval::OneMinute: return "1m";
        case PriceHistoryInterval::OneHour:   return "1h";
        case PriceHistoryInterval::SixHours:  return "6h";
        case PriceHistoryInterval::OneDay:    return "1d";
        case PriceHistoryInterval::OneWeek:   return "1w";
        case PriceHistoryInterval::Max:       return "max";
    }
    return "max";
}

// --- from_string (deserialize, case-insensitive like Rust aliases) ---

inline std::optional<Side> side_from_string(std::string_view s) {
    if (s == "BUY" || s == "buy" || s == "Buy")   return Side::Buy;
    if (s == "SELL" || s == "sell" || s == "Sell")  return Side::Sell;
    return std::nullopt;
}

inline std::optional<OrderType> order_type_from_string(std::string_view s) {
    if (s == "GTC" || s == "gtc") return OrderType::GTC;
    if (s == "GTD" || s == "gtd") return OrderType::GTD;
    if (s == "FOK" || s == "fok") return OrderType::FOK;
    if (s == "FAK" || s == "fak") return OrderType::FAK;
    return std::nullopt;
}

inline std::optional<OrderStatus> order_status_from_string(std::string_view s) {
    if (s == "LIVE"      || s == "live")      return OrderStatus::Live;
    if (s == "MATCHED"   || s == "matched")   return OrderStatus::Matched;
    if (s == "CANCELED"  || s == "canceled")  return OrderStatus::Canceled;
    if (s == "DELAYED"   || s == "delayed")   return OrderStatus::Delayed;
    if (s == "UNMATCHED" || s == "unmatched") return OrderStatus::Unmatched;
    return std::nullopt;
}

inline std::optional<TradeStatus> trade_status_from_string(std::string_view s) {
    if (s == "MATCHED"   || s == "matched")   return TradeStatus::Matched;
    if (s == "MINED"     || s == "mined")     return TradeStatus::Mined;
    if (s == "CONFIRMED" || s == "confirmed") return TradeStatus::Confirmed;
    if (s == "RETRYING"  || s == "retrying")  return TradeStatus::Retrying;
    if (s == "FAILED"    || s == "failed")    return TradeStatus::Failed;
    return std::nullopt;
}

inline std::optional<TraderSide> trader_side_from_string(std::string_view s) {
    if (s == "TAKER" || s == "taker") return TraderSide::Taker;
    if (s == "MAKER" || s == "maker") return TraderSide::Maker;
    return std::nullopt;
}

// Tick size numeric values
inline double tick_size_value(TickSize ts) {
    switch (ts) {
        case TickSize::Tenth:         return 0.1;
        case TickSize::Hundredth:     return 0.01;
        case TickSize::Thousandth:    return 0.001;
        case TickSize::TenThousandth: return 0.0001;
    }
    return 0.01;
}

inline std::optional<TickSize> tick_size_from_double(double v) {
    // Use epsilon-based comparison: IEEE 754 can't represent 0.1 exactly
    constexpr double eps = 1e-9;
    if (v > 0.1  - eps && v < 0.1  + eps) return TickSize::Tenth;
    if (v > 0.01 - eps && v < 0.01 + eps) return TickSize::Hundredth;
    if (v > 0.001  - eps && v < 0.001  + eps) return TickSize::Thousandth;
    if (v > 0.0001 - eps && v < 0.0001 + eps) return TickSize::TenThousandth;
    return std::nullopt;
}

/// Parse tick size from string representation (preferred over double).
inline std::optional<TickSize> tick_size_from_string(std::string_view s) {
    if (s == "0.1")    return TickSize::Tenth;
    if (s == "0.01")   return TickSize::Hundredth;
    if (s == "0.001")  return TickSize::Thousandth;
    if (s == "0.0001") return TickSize::TenThousandth;
    return std::nullopt;
}

// Rounding decimals per tick size (from Rust/TS/Py SDK)
struct RoundConfig {
    int price;
    int size;
    int amount;
};

inline RoundConfig round_config(TickSize ts) {
    switch (ts) {
        case TickSize::Tenth:         return {1, 2, 3};
        case TickSize::Hundredth:     return {2, 2, 4};
        case TickSize::Thousandth:    return {3, 2, 5};
        case TickSize::TenThousandth: return {4, 2, 6};
    }
    return {2, 2, 4};
}

} // namespace polymarket

// Glaze enum mappings for JSON serialization
#ifdef __has_include
#if __has_include(<glaze/glaze.hpp>)
#include <glaze/glaze.hpp>

template<>
struct glz::meta<polymarket::Side> {
    using enum polymarket::Side;
    static constexpr auto value = glz::enumerate("BUY", Buy, "SELL", Sell);
};
#endif
#endif
