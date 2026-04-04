// Unit tests for QueryParams.
// Verifies key=value building, add_opt float serialization (Bug 5 fix),
// and to_string_raw serialization.

#include <catch2/catch_test_macros.hpp>
#include <polymarket/query_params.hpp>
#include <polymarket/gamma/gamma_types.hpp>
#include <optional>
#include <string>

using namespace polymarket;

// ============================================================
// Basic add / to_string_raw
// ============================================================

TEST_CASE("QueryParams empty gives empty string", "[query_params]") {
    QueryParams p;
    REQUIRE(p.empty());
    REQUIRE(p.size() == 0);
    REQUIRE(p.to_string_raw() == "");
}

TEST_CASE("QueryParams single param", "[query_params]") {
    QueryParams p;
    p.add("foo", "bar");
    REQUIRE(p.to_string_raw() == "?foo=bar");
}

TEST_CASE("QueryParams multiple params", "[query_params]") {
    QueryParams p;
    p.add("a", "1").add("b", "2").add("c", "3");
    REQUIRE(p.to_string_raw() == "?a=1&b=2&c=3");
    REQUIRE(p.size() == 3);
}

TEST_CASE("QueryParams preserves insertion order", "[query_params]") {
    QueryParams p;
    p.add("z", "last").add("a", "first");
    auto s = p.to_string_raw();
    REQUIRE(s.find("z=last") < s.find("a=first"));
}

// ============================================================
// add_if — only adds when non-empty
// ============================================================

TEST_CASE("add_if skips empty string_view", "[query_params]") {
    QueryParams p;
    p.add_if("key", "");
    REQUIRE(p.empty());
}

TEST_CASE("add_if includes non-empty string_view", "[query_params]") {
    QueryParams p;
    p.add_if("key", "value");
    REQUIRE(p.to_string_raw() == "?key=value");
}

TEST_CASE("add_if partial: one empty one not", "[query_params]") {
    QueryParams p;
    p.add_if("a", "").add_if("b", "hello");
    REQUIRE(p.size() == 1);
    REQUIRE(p.to_string_raw() == "?b=hello");
}

// ============================================================
// add_opt — optional values
// ============================================================

TEST_CASE("add_opt nullopt skips", "[query_params]") {
    QueryParams p;
    p.add_opt("limit", std::optional<int>{});
    REQUIRE(p.empty());
}

TEST_CASE("add_opt int present", "[query_params]") {
    QueryParams p;
    p.add_opt("limit", std::optional<int>{42});
    REQUIRE(p.to_string_raw() == "?limit=42");
}

TEST_CASE("add_opt bool true", "[query_params]") {
    QueryParams p;
    p.add_opt("active", std::optional<bool>{true});
    REQUIRE(p.to_string_raw() == "?active=true");
}

TEST_CASE("add_opt bool false", "[query_params]") {
    QueryParams p;
    p.add_opt("closed", std::optional<bool>{false});
    REQUIRE(p.to_string_raw() == "?closed=false");
}

TEST_CASE("add_opt string present", "[query_params]") {
    QueryParams p;
    p.add_opt("cursor", std::optional<std::string>{"abc123"});
    REQUIRE(p.to_string_raw() == "?cursor=abc123");
}

TEST_CASE("add_opt string nullopt skips", "[query_params]") {
    QueryParams p;
    p.add_opt("cursor", std::optional<std::string>{});
    REQUIRE(p.empty());
}

// ============================================================
// Bug 5 fix: double serialization is locale-independent
// Uses std::to_chars — no trailing zeros, no comma separator.
// ============================================================

TEST_CASE("add_opt double uses dot separator", "[query_params][bug5]") {
    QueryParams p;
    p.add_opt("price", std::optional<double>{1234.5});
    auto s = p.to_string_raw();
    // Must contain "." not ","
    REQUIRE(s.find('.') != std::string::npos);
    REQUIRE(s.find(',') == std::string::npos);
}

TEST_CASE("add_opt double integer value no trailing zeros", "[query_params][bug5]") {
    QueryParams p;
    p.add_opt("vol_min", std::optional<double>{1000.0});
    auto s = p.to_string_raw();
    // std::to_chars general doesn't emit "1000.000000" like %g / printf
    REQUIRE(s.find("1000") != std::string::npos);
    // Should not have trailing decimal point or zeros
    REQUIRE(s.find("1000.000000") == std::string::npos);
}

TEST_CASE("add_opt double small value", "[query_params][bug5]") {
    QueryParams p;
    p.add_opt("liq_min", std::optional<double>{0.01});
    auto s = p.to_string_raw();
    REQUIRE(s == "?liq_min=0.01");
}

TEST_CASE("add_opt double zero", "[query_params][bug5]") {
    QueryParams p;
    p.add_opt("x", std::optional<double>{0.0});
    auto s = p.to_string_raw();
    REQUIRE(!p.empty());
    REQUIRE(s.find(',') == std::string::npos);
}

TEST_CASE("add_opt double large value", "[query_params][bug5]") {
    QueryParams p;
    p.add_opt("x", std::optional<double>{1e6});
    auto s = p.to_string_raw();
    REQUIRE(s.find(',') == std::string::npos);
}

// ============================================================
// pairs() accessor
// ============================================================

TEST_CASE("pairs() returns all key-value pairs", "[query_params]") {
    QueryParams p;
    p.add("a", "1").add("b", "2");
    const auto& pairs = p.pairs();
    REQUIRE(pairs.size() == 2);
    REQUIRE(pairs[0].first == "a");
    REQUIRE(pairs[0].second == "1");
    REQUIRE(pairs[1].first == "b");
    REQUIRE(pairs[1].second == "2");
}

// ============================================================
// Fluent chaining
// ============================================================

TEST_CASE("add/add_if/add_opt all chain correctly", "[query_params]") {
    QueryParams p;
    p.add("type", "market")
     .add_if("cursor", "")           // skipped
     .add_opt("limit", std::optional<int>{10})
     .add_if("tag", "crypto");
    REQUIRE(p.size() == 3);
    REQUIRE(p.to_string_raw() == "?type=market&limit=10&tag=crypto");
}

// ============================================================
// MarketsFilter::to_query_params — covers gamma_types.hpp lines 85/90
// ============================================================

TEST_CASE("MarketsFilter to_query_params with sports_market_types vector", "[query_params][gamma_types]") {
    MarketsFilter f;
    f.sports_market_types = {"binary", "multi"};
    auto p = f.to_query_params();
    auto s = p.to_string_raw();
    REQUIRE(s.find("sports_market_types=binary") != std::string::npos);
    REQUIRE(s.find("sports_market_types=multi") != std::string::npos);
}

TEST_CASE("MarketsFilter to_query_params empty is empty", "[query_params][gamma_types]") {
    MarketsFilter f;
    auto p = f.to_query_params();
    REQUIRE(p.empty());
}

TEST_CASE("MarketsFilter to_query_params with id and slug vectors", "[query_params][gamma_types]") {
    MarketsFilter f;
    f.id = {"1", "2"};
    f.slug = {"test-slug"};
    f.active = true;
    auto p = f.to_query_params();
    auto s = p.to_string_raw();
    REQUIRE(s.find("id=1") != std::string::npos);
    REQUIRE(s.find("id=2") != std::string::npos);
    REQUIRE(s.find("slug=test-slug") != std::string::npos);
    REQUIRE(s.find("active=true") != std::string::npos);
}

// ============================================================
// EventsFilter::to_query_params — covers gamma_types.hpp line 161
// ============================================================

TEST_CASE("EventsFilter to_query_params with order and slug vectors", "[query_params][gamma_types]") {
    EventsFilter f;
    f.order = {"volume", "endDate"};
    f.slug = {"btc-event"};
    f.id = {"42"};
    f.exclude_tag_id = {"99"};
    f.active = true;
    auto p = f.to_query_params();
    auto s = p.to_string_raw();
    REQUIRE(s.find("order=volume") != std::string::npos);
    REQUIRE(s.find("order=endDate") != std::string::npos);
    REQUIRE(s.find("slug=btc-event") != std::string::npos);
    REQUIRE(s.find("id=42") != std::string::npos);
    REQUIRE(s.find("exclude_tag_id=99") != std::string::npos);
    REQUIRE(s.find("active=true") != std::string::npos);
}

TEST_CASE("EventsFilter to_query_params empty is empty", "[query_params][gamma_types]") {
    EventsFilter f;
    auto p = f.to_query_params();
    REQUIRE(p.empty());
}

// ============================================================
// TagsFilter::to_query_params — covers gamma_types.hpp line 219
// ============================================================

TEST_CASE("TagsFilter to_query_params with fields", "[query_params][gamma_types]") {
    TagsFilter f;
    f.limit = 10;
    f.ascending = true;
    f.is_carousel = false;
    auto p = f.to_query_params();
    auto s = p.to_string_raw();
    REQUIRE(s.find("limit=10") != std::string::npos);
    REQUIRE(s.find("ascending=true") != std::string::npos);
    REQUIRE(s.find("is_carousel=false") != std::string::npos);
}

TEST_CASE("TagsFilter to_query_params empty is empty", "[query_params][gamma_types]") {
    TagsFilter f;
    auto p = f.to_query_params();
    REQUIRE(p.empty());
}

// ============================================================
// SearchFilter::to_query_params — covers events_tag and exclude_tag_id vectors
// ============================================================

TEST_CASE("SearchFilter to_query_params with vectors", "[query_params][gamma_types]") {
    SearchFilter f;
    f.q = "bitcoin";
    f.events_tag = {"crypto", "defi"};
    f.exclude_tag_id = {"5"};
    auto p = f.to_query_params();
    auto s = p.to_string_raw();
    REQUIRE(s.find("q=bitcoin") != std::string::npos);
    REQUIRE(s.find("events_tag=crypto") != std::string::npos);
    REQUIRE(s.find("events_tag=defi") != std::string::npos);
    REQUIRE(s.find("exclude_tag_id=5") != std::string::npos);
}
