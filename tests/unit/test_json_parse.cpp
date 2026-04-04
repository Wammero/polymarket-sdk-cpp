// Unit tests for json/parse.hpp simdjson helpers.
// Verifies get_double string-encoded fallback, optional field handling,
// arena-backed strings, array parsing, and JsonParser/parse_json wrappers.

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <polymarket/json/parse.hpp>
#include <polymarket/core/arena.hpp>
#include <simdjson.h>
#include <string>
#include <optional>
#include <vector>

using namespace polymarket;
using namespace polymarket::json;
using Catch::Approx;

// ============================================================
// Helper: parse JSON and get root object in one step.
// WARNING: simdjson on-demand is forward-only.
// Each TEST_CASE must use its own parser + JSON.
// ============================================================

// ============================================================
// get_double — numeric literal
// ============================================================

TEST_CASE("get_double numeric value", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"price": 0.65})";
    auto doc = parser.parse(json);
    REQUIRE(doc.error() == simdjson::SUCCESS);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    auto err = get_double(obj, "price", v);
    REQUIRE(err == simdjson::SUCCESS);
    REQUIRE(v == Approx(0.65));
}

TEST_CASE("get_double integer literal", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"x": 42})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double(obj, "x", v) == simdjson::SUCCESS);
    REQUIRE(v == Approx(42.0));
}

// ============================================================
// get_double — string-encoded number fallback
// This is the core feature: "0.55" → 0.55 via from_chars
// ============================================================

TEST_CASE("get_double string-encoded '0.65'", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"price": "0.65"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    auto err = get_double(obj, "price", v);
    REQUIRE(err == simdjson::SUCCESS);
    REQUIRE(v == Approx(0.65));
}

TEST_CASE("get_double string-encoded '1000000.5'", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"vol": "1000000.5"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double(obj, "vol", v) == simdjson::SUCCESS);
    REQUIRE(v == Approx(1000000.5));
}

TEST_CASE("get_double string-encoded '0' (zero)", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"val": "0"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = -1;
    REQUIRE(get_double(obj, "val", v) == simdjson::SUCCESS);
    REQUIRE(v == Approx(0.0));
}

TEST_CASE("get_double string non-numeric returns error", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"val": "abc"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double(obj, "val", v) != simdjson::SUCCESS);
}

TEST_CASE("get_double missing field returns error", "[json_parse][double]") {
    JsonParser parser;
    std::string json = R"({"other": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double(obj, "price", v) == simdjson::NO_SUCH_FIELD);
}

// ============================================================
// get_optional_double
// ============================================================

TEST_CASE("get_optional_double present", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"spread": 0.02})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<double> v;
    REQUIRE(get_optional_double(obj, "spread", v) == simdjson::SUCCESS);
    REQUIRE(v.has_value());
    REQUIRE(*v == Approx(0.02));
}

TEST_CASE("get_optional_double missing field → nullopt", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"other": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<double> v;
    REQUIRE(get_optional_double(obj, "spread", v) == simdjson::SUCCESS);
    REQUIRE(!v.has_value());
}

TEST_CASE("get_optional_double null → nullopt", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"spread": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<double> v;
    REQUIRE(get_optional_double(obj, "spread", v) == simdjson::SUCCESS);
    REQUIRE(!v.has_value());
}

TEST_CASE("get_optional_double string-encoded", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"price": "0.99"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<double> v;
    REQUIRE(get_optional_double(obj, "price", v) == simdjson::SUCCESS);
    REQUIRE(v.has_value());
    REQUIRE(*v == Approx(0.99));
}

// ============================================================
// get_optional_string
// ============================================================

TEST_CASE("get_optional_string present", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"name": "Alice"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<std::string> v;
    REQUIRE(get_optional_string(obj, "name", v) == simdjson::SUCCESS);
    REQUIRE(v.has_value());
    REQUIRE(*v == "Alice");
}

TEST_CASE("get_optional_string missing → nullopt", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"other": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<std::string> v;
    REQUIRE(get_optional_string(obj, "name", v) == simdjson::SUCCESS);
    REQUIRE(!v.has_value());
}

TEST_CASE("get_optional_string null → nullopt", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"name": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<std::string> v;
    REQUIRE(get_optional_string(obj, "name", v) == simdjson::SUCCESS);
    REQUIRE(!v.has_value());
}

// ============================================================
// get_optional_bool
// ============================================================

TEST_CASE("get_optional_bool true", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"active": true})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<bool> v;
    REQUIRE(get_optional_bool(obj, "active", v) == simdjson::SUCCESS);
    REQUIRE(v.has_value());
    REQUIRE(*v == true);
}

TEST_CASE("get_optional_bool false", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"closed": false})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<bool> v;
    REQUIRE(get_optional_bool(obj, "closed", v) == simdjson::SUCCESS);
    REQUIRE(v.has_value());
    REQUIRE(*v == false);
}

TEST_CASE("get_optional_bool missing → nullopt", "[json_parse][optional]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<bool> v;
    REQUIRE(get_optional_bool(obj, "active", v) == simdjson::SUCCESS);
    REQUIRE(!v.has_value());
}

// ============================================================
// get_bool_default — field missing/null → keep default
// ============================================================

TEST_CASE("get_bool_default keeps default when missing", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool v = true;
    REQUIRE(get_bool_default(obj, "active", v) == simdjson::SUCCESS);
    REQUIRE(v == true);  // unchanged
}

TEST_CASE("get_bool_default overwrites when present", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"active": false})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool v = true;
    REQUIRE(get_bool_default(obj, "active", v) == simdjson::SUCCESS);
    REQUIRE(v == false);
}

TEST_CASE("get_bool_default keeps default on null", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"active": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool v = true;
    REQUIRE(get_bool_default(obj, "active", v) == simdjson::SUCCESS);
    REQUIRE(v == true);
}

// ============================================================
// get_double_default — field missing/null → keep default
// ============================================================

TEST_CASE("get_double_default keeps default when missing", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 99.9;
    REQUIRE(get_double_default(obj, "price", v) == simdjson::SUCCESS);
    REQUIRE(v == Approx(99.9));
}

TEST_CASE("get_double_default string-encoded", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"price": "0.42"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double_default(obj, "price", v) == simdjson::SUCCESS);
    REQUIRE(v == Approx(0.42));
}

// ============================================================
// get_string_array
// ============================================================

TEST_CASE("get_string_array empty array", "[json_parse][array]") {
    JsonParser parser;
    std::string json = R"({"tags": []})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::vector<std::string> out;
    REQUIRE(get_string_array(obj, "tags", out) == simdjson::SUCCESS);
    REQUIRE(out.empty());
}

TEST_CASE("get_string_array with elements", "[json_parse][array]") {
    JsonParser parser;
    std::string json = R"({"ids": ["a", "b", "c"]})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::vector<std::string> out;
    REQUIRE(get_string_array(obj, "ids", out) == simdjson::SUCCESS);
    REQUIRE(out.size() == 3);
    REQUIRE(out[0] == "a");
    REQUIRE(out[1] == "b");
    REQUIRE(out[2] == "c");
}

TEST_CASE("get_string_array missing field → empty (SUCCESS)", "[json_parse][array]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::vector<std::string> out;
    REQUIRE(get_string_array(obj, "tags", out) == simdjson::SUCCESS);
    REQUIRE(out.empty());
}

TEST_CASE("get_string_array null → empty (SUCCESS)", "[json_parse][array]") {
    JsonParser parser;
    std::string json = R"({"tags": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::vector<std::string> out;
    REQUIRE(get_string_array(obj, "tags", out) == simdjson::SUCCESS);
    REQUIRE(out.empty());
}

// ============================================================
// get_int64 / get_uint64 / get_int
// ============================================================

TEST_CASE("get_int64 present", "[json_parse][int]") {
    JsonParser parser;
    std::string json = R"({"ts": 1711900800})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    int64_t v = 0;
    REQUIRE(get_int64(obj, "ts", v) == simdjson::SUCCESS);
    REQUIRE(v == 1711900800LL);
}

TEST_CASE("get_uint64 present", "[json_parse][int]") {
    JsonParser parser;
    std::string json = R"({"count": 999999999999})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    uint64_t v = 0;
    REQUIRE(get_uint64(obj, "count", v) == simdjson::SUCCESS);
    REQUIRE(v == 999999999999ULL);
}

TEST_CASE("get_int valid value", "[json_parse][int]") {
    JsonParser parser;
    std::string json = R"({"n": 42})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    int v = 0;
    REQUIRE(get_int(obj, "n", v) == simdjson::SUCCESS);
    REQUIRE(v == 42);
}

TEST_CASE("get_int overflow returns error", "[json_parse][int]") {
    JsonParser parser;
    std::string json = R"({"n": 99999999999})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    int v = 0;
    REQUIRE(get_int(obj, "n", v) != simdjson::SUCCESS);
}

TEST_CASE("get_optional_double bad string number returns error", "[json_parse][optional]") {
    // String value that is not a valid number: triggers INCORRECT_TYPE
    JsonParser parser;
    std::string json = R"({"price": "not-a-number"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::optional<double> v;
    REQUIRE(get_optional_double(obj, "price", v) == simdjson::INCORRECT_TYPE);
}

TEST_CASE("JsonParser zero-copy path when string has extra capacity", "[json_parse][parser]") {
    // Reserve enough capacity for SIMDJSON_PADDING — triggers the zero-copy branch
    JsonParser parser;
    std::string json = R"({"x": 1})";
    json.reserve(json.size() + simdjson::SIMDJSON_PADDING + 1);
    auto doc = parser.parse(json);
    REQUIRE(doc.error() == simdjson::SUCCESS);
    auto obj = doc.value_unsafe().get_object().value_unsafe();
    int64_t v = 0;
    REQUIRE(get_int64(obj, "x", v) == simdjson::SUCCESS);
    REQUIRE(v == 1);
}

// ============================================================
// JsonParser — reuse across calls
// ============================================================

TEST_CASE("JsonParser reusable across multiple parses", "[json_parse][parser]") {
    JsonParser parser;

    {
        std::string json = R"({"a": 1})";
        auto doc = parser.parse(json);
        REQUIRE(doc.error() == simdjson::SUCCESS);
    }
    {
        std::string json = R"({"b": "hello"})";
        auto doc = parser.parse(json);
        REQUIRE(doc.error() == simdjson::SUCCESS);
    }
    {
        std::string json = R"({"c": true})";
        auto doc = parser.parse(json);
        REQUIRE(doc.error() == simdjson::SUCCESS);
    }
}

TEST_CASE("JsonParser: get_object fails on non-object JSON", "[json_parse][parser]") {
    // simdjson on-demand is lazy — structural errors surface on value access.
    // Test that get_object() fails when root is not an object.
    JsonParser parser;
    std::string json = R"([1, 2, 3])";  // array, not object
    auto doc = parser.parse(json);
    REQUIRE(doc.error() == simdjson::SUCCESS);  // iterate() succeeds
    simdjson::ondemand::object obj;
    REQUIRE(doc.value_unsafe().get_object().get(obj) != simdjson::SUCCESS);
}

TEST_CASE("JsonParser const parse works", "[json_parse][parser]") {
    JsonParser parser;
    const std::string json = R"({"x": 42})";
    auto doc = parser.parse(json);
    REQUIRE(doc.error() == simdjson::SUCCESS);
}

// ============================================================
// parse_json template
// ============================================================

TEST_CASE("parse_json successful parse", "[json_parse][template]") {
    JsonParser parser;
    std::string json = R"({"value": 3.14})";

    struct Out { double value = 0; };
    auto result = parse_json<Out>(parser, json, [](auto& doc, Out& out) {
        auto obj = doc.get_object();
        if (obj.error()) return obj.error();
        auto o = obj.value_unsafe();
        return get_double(o, "value", out.value);
    });

    REQUIRE(result.has_value());
    REQUIRE(result->value == Approx(3.14));
}

TEST_CASE("parse_json wrong root type returns error", "[json_parse][template]") {
    // simdjson on-demand: errors surface on value access.
    // Passing an array when parse_fn expects an object → get_object() fails.
    JsonParser parser;
    std::string json = R"([1, 2, 3])";

    struct Out { double price = 0; };
    auto result = parse_json<Out>(parser, json, [](auto& doc, Out& out) {
        auto obj = doc.get_object();
        if (obj.error()) return obj.error();  // INCORRECT_TYPE for array
        auto o = obj.value_unsafe();
        return get_double(o, "price", out.price);
    });

    REQUIRE(!result.has_value());
}

TEST_CASE("parse_json null root returns error", "[json_parse][template]") {
    JsonParser parser;
    std::string json = R"(null)";

    struct Out { double price = 0; };
    auto result = parse_json<Out>(parser, json, [](auto& doc, Out& out) {
        auto obj = doc.get_object();
        if (obj.error()) return obj.error();  // INCORRECT_TYPE for null
        auto o = obj.value_unsafe();
        return get_double(o, "price", out.price);
    });

    REQUIRE(!result.has_value());
}

TEST_CASE("parse_json missing field returns error", "[json_parse][template]") {
    JsonParser parser;
    std::string json = R"({"other": 1})";

    struct Out { double price = 0; };
    auto result = parse_json<Out>(parser, json, [](auto& doc, Out& out) {
        auto obj = doc.get_object();
        if (obj.error()) return obj.error();
        auto o = obj.value_unsafe();
        return get_double(o, "price", out.price);  // field missing
    });

    REQUIRE(!result.has_value());
}

TEST_CASE("parse_json empty input triggers doc.error path", "[json_parse][template]") {
    // Empty string causes simdjson to return EMPTY error immediately at parse time.
    // This covers parse.hpp lines 362-363 (the doc.error() != SUCCESS branch).
    JsonParser parser;
    std::string json = "";  // simdjson returns EMPTY for empty input

    struct Out { double price = 0; };
    auto result = parse_json<Out>(parser, json, [](auto& doc, Out& out) {
        auto obj = doc.get_object();
        if (obj.error()) return obj.error();
        auto o = obj.value_unsafe();
        return get_double(o, "price", out.price);
    });

    REQUIRE(!result.has_value());
}

// ============================================================
// get_double_default — INCORRECT_TYPE path (parse.hpp line 227)
// A string value that is not a valid number triggers the error branch.
// ============================================================

TEST_CASE("get_double_default non-numeric string returns INCORRECT_TYPE", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"price": "not-a-number"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 0;
    REQUIRE(get_double_default(obj, "price", v) == simdjson::INCORRECT_TYPE);
}

TEST_CASE("get_double_default partially valid string returns INCORRECT_TYPE", "[json_parse][default]") {
    // "1.5xyz" → from_chars parses "1.5" but ptr != end → INCORRECT_TYPE
    JsonParser parser;
    std::string json = R"({"x": "1.5xyz"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    double v = 99;
    REQUIRE(get_double_default(obj, "x", v) == simdjson::INCORRECT_TYPE);
}

// ============================================================
// get_string_default — FixedStr overload
// ============================================================

TEST_CASE("get_string_default FixedStr present value", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"name": "polymarket"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<32> out;
    REQUIRE(get_string_default(obj, "name", out) == simdjson::SUCCESS);
    REQUIRE(std::string_view(out) == "polymarket");
}

TEST_CASE("get_string_default FixedStr null keeps default", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"name": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<32> out("default");
    REQUIRE(get_string_default(obj, "name", out) == simdjson::SUCCESS);
    REQUIRE(std::string_view(out) == "default");
}

TEST_CASE("get_string_default FixedStr missing keeps default", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<32> out("kept");
    REQUIRE(get_string_default(obj, "name", out) == simdjson::SUCCESS);
    REQUIRE(std::string_view(out) == "kept");
}

// ============================================================
// get_string_default — std::string overload
// ============================================================

TEST_CASE("get_string_default string present value", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"key": "value"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::string out = "old";
    REQUIRE(get_string_default(obj, "key", out) == simdjson::SUCCESS);
    REQUIRE(out == "value");
}

TEST_CASE("get_string_default string null keeps default", "[json_parse][default]") {
    JsonParser parser;
    std::string json = R"({"key": null})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::string out = "original";
    REQUIRE(get_string_default(obj, "key", out) == simdjson::SUCCESS);
    REQUIRE(out == "original");
}

// ============================================================
// get_string_array — error path (non-array field)
// ============================================================

TEST_CASE("get_string_array integer field returns error", "[json_parse][array]") {
    // Integer instead of array → get_array() fails → returns error
    JsonParser parser;
    std::string json = R"({"tags": 42})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::vector<std::string> out;
    REQUIRE(get_string_array(obj, "tags", out) != simdjson::SUCCESS);
}

// ============================================================
// Arena-backed get_string — zero-copy path
// ============================================================

// ============================================================
// get_string required — std::string overload (parse.hpp lines 22-25)
// ============================================================

TEST_CASE("get_string required std::string present", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"key": "value123"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::string out;
    REQUIRE(get_string(obj, "key", out) == simdjson::SUCCESS);
    REQUIRE(out == "value123");
}

TEST_CASE("get_string required FixedStr fits in capacity", "[json_parse][required]") {
    // Covers parse.hpp lines 37-38 (out = sv; return SUCCESS) for FixedStr overload
    JsonParser parser;
    std::string json = R"({"id": "abc"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<16> out;
    REQUIRE(get_string(obj, "id", out) == simdjson::SUCCESS);
    REQUIRE(std::string_view(out) == "abc");
}

TEST_CASE("get_string required std::string missing returns error", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"other": "x"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    std::string out;
    REQUIRE(get_string(obj, "key", out) != simdjson::SUCCESS);
}

// ============================================================
// get_string required — FixedStr overload capacity exceeded (parse.hpp line 36)
// ============================================================

TEST_CASE("get_string FixedStr capacity exceeded returns CAPACITY", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"id": "this-is-a-very-long-string-exceeding-capacity"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<4> out;  // capacity=4, string is much longer
    REQUIRE(get_string(obj, "id", out) == simdjson::CAPACITY);
}

TEST_CASE("get_string FixedStr<4> success path (string fits)", "[json_parse][required]") {
    // Covers parse.hpp lines 37-38 for FixedStr<4> instantiation
    JsonParser parser;
    std::string json = R"({"x": "ab"})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    FixedStr<4> out;
    REQUIRE(get_string(obj, "x", out) == simdjson::SUCCESS);
    REQUIRE(std::string_view(out) == "ab");
}

// ============================================================
// get_bool required (parse.hpp lines 99-102)
// ============================================================

TEST_CASE("get_bool required true value", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"active": true})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool out = false;
    REQUIRE(get_bool(obj, "active", out) == simdjson::SUCCESS);
    REQUIRE(out == true);
}

TEST_CASE("get_bool required false value", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"active": false})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool out = true;
    REQUIRE(get_bool(obj, "active", out) == simdjson::SUCCESS);
    REQUIRE(out == false);
}

TEST_CASE("get_bool required missing returns error", "[json_parse][required]") {
    JsonParser parser;
    std::string json = R"({"x": 1})";
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    bool out = false;
    REQUIRE(get_bool(obj, "active", out) != simdjson::SUCCESS);
}

TEST_CASE("get_string arena-backed copies string_view", "[json_parse][arena]") {
    JsonParser parser;
    std::string json = R"({"label": "hello"})";
    json.reserve(json.size() + simdjson::SIMDJSON_PADDING + 1);  // zero-copy path
    auto doc = parser.parse(json);
    auto obj = doc.value_unsafe().get_object().value_unsafe();

    Arena arena(64);
    std::string_view out;
    REQUIRE(get_string(obj, "label", out, arena) == simdjson::SUCCESS);
    REQUIRE(out == "hello");
}
