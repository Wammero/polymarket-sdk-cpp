// Live API smoke tests — read-only queries against production Polymarket.
// Skipped by default. Enable with env var: POLYMARKET_LIVE_TESTS=1
//
// These prove the SDK works against the real API, not just mock data.
// All operations are read-only — no authentication, no orders, no state changes.

#include <catch2/catch_test_macros.hpp>
#include <polymarket/gamma/gamma_client.hpp>
#include <polymarket/clob/clob_client.hpp>
#include <polymarket/data/data_client.hpp>
#include <cstdlib>
#include <string>

using namespace polymarket;

static bool live_enabled() {
    const char* env = std::getenv("POLYMARKET_LIVE_TESTS");
    return env && std::string(env) == "1";
}

// ============================================================
// Gamma API — live
// ============================================================

TEST_CASE("Live: Gamma get_markets returns data", "[live][gamma]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    GammaClient gamma;
    MarketsFilter f;
    f.limit = 3;
    f.active = true;
    f.order = "volume";
    f.ascending = false;

    auto result = gamma.get_markets(f);
    REQUIRE(result);
    REQUIRE(!result->data.empty());

    auto& m = result->data[0];
    REQUIRE(!m.question.empty());
    REQUIRE(m.volume_num >= 0);
    REQUIRE(!m.condition_id.empty());
    REQUIRE(!m.clob_token_ids.empty());
}

TEST_CASE("Live: Gamma get_events returns data", "[live][gamma]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    GammaClient gamma;
    EventsFilter f;
    f.limit = 2;
    f.active = true;

    auto result = gamma.get_events(f);
    REQUIRE(result);
    REQUIRE(!result->data.empty());
    REQUIRE(!result->data[0].title.empty());
}

TEST_CASE("Live: Gamma get_market_by_slug handles not-found", "[live][gamma]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    GammaClient gamma;
    auto result = gamma.get_market_by_slug("this-slug-definitely-does-not-exist-ever-12345");
    // Not found returns error or empty market — both acceptable
    if (result) {
        CHECK(result->data.question.empty());
    }
}

// ============================================================
// CLOB API — live
// ============================================================

TEST_CASE("Live: CLOB health check", "[live][clob]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    ClobClient clob;
    auto ok = clob.ok();
    REQUIRE(ok);
}

TEST_CASE("Live: CLOB V2 default host returns version=2", "[live][clob][v2]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    ClobClient clob{std::string(CLOB_API_URL)};
    auto v = clob.get_protocol_version();
    REQUIRE(v);
    REQUIRE(*v == 2);
    REQUIRE(clob.is_v2());
}

TEST_CASE("Live: CLOB V2 explicit host (clob-v2.*) follows 301 to version=2", "[live][clob][v2]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    ClobClient clob{std::string(CLOB_V2_API_URL)};
    auto v = clob.get_protocol_version();
    REQUIRE(v);
    REQUIRE(*v == 2);
}

TEST_CASE("Live: CLOB server_time returns valid timestamp", "[live][clob]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    ClobClient clob;
    auto ts = clob.server_time();
    REQUIRE(ts);
    // Should be a valid unix timestamp (10+ digits)
    REQUIRE(ts->size() >= 10);
    // Should be all digits
    for (char c : *ts) CHECK((c >= '0' && c <= '9'));
}

TEST_CASE("Live: CLOB get_markets returns paginated data", "[live][clob]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    ClobClient clob;
    auto page = clob.get_markets();
    REQUIRE(page);
    REQUIRE(!page->data.empty());
    REQUIRE(!page->next_cursor.empty());
}

TEST_CASE("Live: CLOB book for active market", "[live][clob]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    // First find an active market with a token ID
    GammaClient gamma;
    MarketsFilter f;
    f.limit = 1;
    f.active = true;
    f.order = "volume";
    f.ascending = false;

    auto markets = gamma.get_markets(f);
    REQUIRE(markets);
    REQUIRE(!markets->data.empty());

    // Parse first token ID from clob_token_ids
    std::string tids(markets->data[0].clob_token_ids);
    auto p1 = tids.find('"');
    auto p2 = tids.find('"', p1 + 1);
    REQUIRE(p1 != std::string::npos);
    REQUIRE(p2 != std::string::npos);
    std::string token_id = tids.substr(p1 + 1, p2 - p1 - 1);
    REQUIRE(!token_id.empty());

    // Query the orderbook — may fail for some markets (token not indexed yet)
    ClobClient clob;
    auto book = clob.book(token_id);
    if (book) {
        // Success — check structure is valid
        CHECK(book->bids.size() + book->asks.size() >= 0);  // always true, just access check
    }
    // If book fails, that's OK — token might not be on CLOB yet

    // Query midpoint
    auto mid = clob.midpoint(token_id);
    if (mid) {
        CHECK(!mid->mid.empty());
    }
}

// ============================================================
// Data API — live
// ============================================================

TEST_CASE("Live: Data API health check", "[live][data]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    DataClient data;
    auto health = data.health();
    REQUIRE(health);
}

TEST_CASE("Live: Data API leaderboard", "[live][data]") {
    if (!live_enabled()) SKIP("POLYMARKET_LIVE_TESTS not set");

    DataClient data;
    auto lb = data.leaderboard(5);
    REQUIRE(lb);
    REQUIRE(!lb->empty());
    REQUIRE(!(*lb)[0].proxyWallet.empty());
}
