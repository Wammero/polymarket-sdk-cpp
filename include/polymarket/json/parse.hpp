#pragma once

#include <polymarket/core/arena.hpp>
#include <polymarket/core/fixed_str.hpp>
#include <polymarket/core/small_vector.hpp>
#include <polymarket/error.hpp>
#include <simdjson.h>
#include <charconv>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace polymarket::json {

// Portable string_view → double. Uses std::from_chars where supported (GCC/libstdc++),
// falls back to strtod for AppleClang/libc++ which lacks from_chars for floating point.
namespace detail {
inline bool parse_double(std::string_view sv, double& out) {
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), out);
    return ec == std::errc{} && ptr == sv.data() + sv.size();
#else
    // strtod needs null-terminated string — copy if not already
    char buf[64];
    if (sv.size() >= sizeof(buf)) return false;
    std::memcpy(buf, sv.data(), sv.size());
    buf[sv.size()] = '\0';
    char* end = nullptr;
    out = std::strtod(buf, &end);
    return end == buf + sv.size();
#endif
}
} // namespace detail

// ============================================================
// Helper: extract fields from simdjson on-demand objects
// ============================================================

// Required string → std::string
inline simdjson::error_code get_string(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        std::string& out) {
    return obj[key].get_string(out);
}

// Required string → FixedStr<N> (validates length, returns error if too long)
template<std::size_t N>
inline simdjson::error_code get_string(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        FixedStr<N>& out) {
    std::string_view sv;
    auto err = obj[key].get_string().get(sv);
    if (err) return err;
    if (sv.size() > N) return simdjson::CAPACITY;
    out = sv;
    return simdjson::SUCCESS;
}

// Required string → arena-backed string_view
inline simdjson::error_code get_string(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        std::string_view& out,
                                        Arena& arena) {
    std::string_view sv;
    auto err = obj[key].get_string().get(sv);
    if (err) return err;
    out = arena.copy_string(sv);
    return simdjson::SUCCESS;
}

// Required double (handles both numeric 0.55 and string-encoded "0.55")
inline simdjson::error_code get_double(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        double& out) {
    simdjson::ondemand::value val;
    auto err = obj[key].get(val);
    if (err) return err;
    // Try number first
    if (!val.get_double().get(out)) return simdjson::SUCCESS;
    // Fallback: string-encoded number ("0.55")
    std::string_view sv;
    if (!val.get_string().get(sv)) {
        if (detail::parse_double(sv, out)) return simdjson::SUCCESS;
    }
    return simdjson::INCORRECT_TYPE;
}

// Required int64
inline simdjson::error_code get_int64(simdjson::ondemand::object& obj,
                                       std::string_view key,
                                       int64_t& out) {
    return obj[key].get_int64().get(out);
}

// Required uint64
inline simdjson::error_code get_uint64(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        uint64_t& out) {
    return obj[key].get_uint64().get(out);
}

// Required int (via int64, with range check)
inline simdjson::error_code get_int(simdjson::ondemand::object& obj,
                                     std::string_view key,
                                     int& out) {
    int64_t v;
    auto err = obj[key].get_int64().get(v);
    if (!err) {
        if (v < INT_MIN || v > INT_MAX) return simdjson::NUMBER_OUT_OF_RANGE;
        out = static_cast<int>(v);
    }
    return err;
}

// Required bool
inline simdjson::error_code get_bool(simdjson::ondemand::object& obj,
                                      std::string_view key,
                                      bool& out) {
    return obj[key].get_bool().get(out);
}

// ============================================================
// Optional field helpers (return SUCCESS even if field missing)
// ============================================================

// Capture a field's value once — safe for forward-only iteration.
// Returns NO_SUCH_FIELD if key missing, SUCCESS if captured (including null).
inline simdjson::error_code find_field(simdjson::ondemand::object& obj,
                                        std::string_view key,
                                        simdjson::ondemand::value& val) {
    return obj[key].get(val);
}

// Optional string → std::optional<std::string>
inline simdjson::error_code get_optional_string(simdjson::ondemand::object& obj,
                                                 std::string_view key,
                                                 std::optional<std::string>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;  // null → nullopt
    std::string temp;
    if ((err = val.get_string(temp))) return err;
    out = std::move(temp);
    return simdjson::SUCCESS;
}

// Optional string → std::optional<FixedStr<N>>
template<std::size_t N>
inline simdjson::error_code get_optional_string(simdjson::ondemand::object& obj,
                                                 std::string_view key,
                                                 std::optional<FixedStr<N>>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    std::string_view sv;
    if ((err = val.get_string().get(sv))) return err;
    if (sv.size() > N) return simdjson::CAPACITY;
    out = FixedStr<N>(sv);
    return simdjson::SUCCESS;
}

// Optional double (handles string-encoded numbers)
inline simdjson::error_code get_optional_double(simdjson::ondemand::object& obj,
                                                 std::string_view key,
                                                 std::optional<double>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    double v;
    if (!val.get_double().get(v)) { out = v; return simdjson::SUCCESS; }
    std::string_view sv;
    if (!val.get_string().get(sv)) {
        if (detail::parse_double(sv, v)) { out = v; return simdjson::SUCCESS; }
    }
    return simdjson::INCORRECT_TYPE;
}

// Optional int
inline simdjson::error_code get_optional_int(simdjson::ondemand::object& obj,
                                              std::string_view key,
                                              std::optional<int>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    int64_t v;
    if ((err = val.get_int64().get(v))) return err;
    if (v < INT_MIN || v > INT_MAX) return simdjson::NUMBER_OUT_OF_RANGE;
    out = static_cast<int>(v);
    return simdjson::SUCCESS;
}

// Optional bool
inline simdjson::error_code get_optional_bool(simdjson::ondemand::object& obj,
                                               std::string_view key,
                                               std::optional<bool>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    bool v;
    if ((err = val.get_bool().get(v))) return err;
    out = v;
    return simdjson::SUCCESS;
}

// Bool with default (field missing or null → keep default)
inline simdjson::error_code get_bool_default(simdjson::ondemand::object& obj,
                                              std::string_view key,
                                              bool& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    return val.get_bool().get(out);
}

// Double with default (field missing or null → keep default)
// Handles string-encoded numbers ("0.55" → 0.55)
inline simdjson::error_code get_double_default(simdjson::ondemand::object& obj,
                                                std::string_view key,
                                                double& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    if (!val.get_double().get(out)) return simdjson::SUCCESS;
    std::string_view sv;
    if (!val.get_string().get(sv)) {
        if (detail::parse_double(sv, out)) return simdjson::SUCCESS;
    }
    return simdjson::INCORRECT_TYPE;
}

// FixedStr with default (field missing or null → keep existing value)
template<std::size_t N>
inline simdjson::error_code get_string_default(simdjson::ondemand::object& obj,
                                                std::string_view key,
                                                FixedStr<N>& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    std::string_view sv;
    if ((err = val.get_string().get(sv))) return err;
    if (sv.size() > N) return simdjson::CAPACITY;
    out = sv;
    return simdjson::SUCCESS;
}

// String with default (field missing or null → keep existing value)
inline simdjson::error_code get_string_default(simdjson::ondemand::object& obj,
                                                std::string_view key,
                                                std::string& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    return val.get_string(out);
}

// ============================================================
// Arena-backed optional/default string helpers
// ============================================================

// Optional string → arena-backed optional<string_view>
inline simdjson::error_code get_optional_string(simdjson::ondemand::object& obj,
                                                 std::string_view key,
                                                 std::optional<std::string_view>& out,
                                                 Arena& arena) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    std::string_view sv;
    if ((err = val.get_string().get(sv))) return err;
    out = arena.copy_string(sv);
    return simdjson::SUCCESS;
}

// String with default → arena-backed string_view (missing/null → keep existing)
inline simdjson::error_code get_string_default(simdjson::ondemand::object& obj,
                                                std::string_view key,
                                                std::string_view& out,
                                                Arena& arena) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;
    std::string_view sv;
    if ((err = val.get_string().get(sv))) return err;
    out = arena.copy_string(sv);
    return simdjson::SUCCESS;
}

// ============================================================
// Array parsing helpers
// ============================================================

// Parse array of strings → vector/SmallVector<string>
// Handles: missing field → empty, null → empty, array → parse elements
template<typename Container = std::vector<std::string>>
inline simdjson::error_code get_string_array(simdjson::ondemand::object& obj,
                                              std::string_view key,
                                              Container& out) {
    simdjson::ondemand::value val;
    auto err = find_field(obj, key, val);
    if (err == simdjson::NO_SUCH_FIELD) return simdjson::SUCCESS;
    if (err) return err;
    if (val.is_null()) return simdjson::SUCCESS;  // null → empty
    simdjson::ondemand::array arr;
    if ((err = val.get_array().get(arr))) return err;
    for (auto elem : arr) {
        std::string_view sv;
        if (auto e = elem.get_string().get(sv)) return e;
        out.push_back(std::string(sv));
    }
    return simdjson::SUCCESS;
}

// ============================================================
// Top-level parse function: string → Result<T>
// ============================================================

// Parser wrapper — owns a simdjson parser, reusable across calls.
// Each client (ClobClient, GammaClient) holds one of these.
class JsonParser {
public:
    JsonParser() = default;

    // Parse JSON string into a document.
    // Zero-copy if string has enough capacity for SIMDJSON_PADDING.
    // Falls back to padded copy only when needed.
    simdjson::simdjson_result<simdjson::ondemand::document>
    parse(std::string& json) {
        // If the string's buffer has room for padding, use it directly (zero-copy)
        if (json.capacity() >= json.size() + simdjson::SIMDJSON_PADDING) {
            return parser_.iterate(json.data(), json.size(), json.capacity());
        }
        // Otherwise, copy into padded buffer (rare for HttpClient responses)
        padded_ = simdjson::padded_string(json);
        return parser_.iterate(padded_);
    }

    // Const version — always copies (for string literals, const refs)
    simdjson::simdjson_result<simdjson::ondemand::document>
    parse(const std::string& json) {
        padded_ = simdjson::padded_string(json);
        return parser_.iterate(padded_);
    }

private:
    simdjson::ondemand::parser parser_;
    simdjson::padded_string padded_;
};

// Convenience: parse JSON string into Result<T> using a parse function
// parse_fn signature: simdjson::error_code(simdjson::ondemand::document&, T&)
template<typename T, typename ParseFn>
Result<T> parse_json(JsonParser& parser, std::string& json, ParseFn&& parse_fn) {
    auto doc = parser.parse(json);
    if (doc.error()) {
        return std::unexpected(Error::internal(
            std::string("JSON parse error: ") + simdjson::error_message(doc.error())));
    }
    T result{};
    auto err = parse_fn(doc.value_unsafe(), result);
    if (err) {
        return std::unexpected(Error::internal(
            std::string("JSON field error: ") + simdjson::error_message(err)));
    }
    return result;
}

} // namespace polymarket::json
