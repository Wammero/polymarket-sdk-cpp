// Tests for RTDS (Real-Time Data Streaming) types and parsing.

#include <catch2/catch_test_macros.hpp>
#include <polymarket/types/rtds.hpp>
#include <glaze/glaze.hpp>
#include <string>
#include <vector>

using namespace polymarket;

// ============================================================
// RtdsTrade parsing
// ============================================================

TEST_CASE("RTDS parse trade payload", "[rtds][parse]") {
    std::string json = R"({
        "asset": "71321045679252212594626385532706912750332728571942532289631379312455583992563",
        "slug": "will-btc-hit-100k",
        "title": "Will BTC hit $100k?",
        "outcome": "Yes",
        "price": 0.65,
        "size": 1000.0,
        "side": "BUY",
        "proxyWallet": "0x1234567890abcdef1234567890abcdef12345678",
        "transactionHash": "0xdeadbeef",
        "timestamp": 1700000000
    })";

    RtdsTrade trade{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(trade, json);
    REQUIRE(!ec);
    CHECK(trade.asset == "71321045679252212594626385532706912750332728571942532289631379312455583992563");
    CHECK(trade.slug == "will-btc-hit-100k");
    CHECK(trade.title == "Will BTC hit $100k?");
    CHECK(trade.outcome == "Yes");
    CHECK(trade.price == 0.65);
    CHECK(trade.size == 1000.0);
    CHECK(trade.side == "BUY");
    CHECK(trade.proxyWallet == "0x1234567890abcdef1234567890abcdef12345678");
    CHECK(trade.transactionHash == "0xdeadbeef");
    CHECK(trade.timestamp == 1700000000);
}

TEST_CASE("RTDS parse trade with optional fields", "[rtds][parse]") {
    std::string json = R"({
        "asset": "token123",
        "slug": "test-market",
        "title": "Test",
        "outcome": "No",
        "price": 0.35,
        "size": 50.0,
        "side": "SELL",
        "proxyWallet": "0xwallet",
        "transactionHash": "0xtx",
        "timestamp": 1700000001,
        "pseudonym": "WhaleTrader",
        "conditionId": "0xcondition123",
        "eventSlug": "big-event"
    })";

    RtdsTrade trade{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(trade, json);
    REQUIRE(!ec);
    CHECK(trade.pseudonym.value_or("") == "WhaleTrader");
    CHECK(trade.conditionId.value_or("") == "0xcondition123");
    CHECK(trade.eventSlug.value_or("") == "big-event");
}

// ============================================================
// RtdsEnvelope parsing
// ============================================================

TEST_CASE("RTDS parse envelope", "[rtds][parse]") {
    std::string json = R"({
        "type": "trades",
        "payload": {
            "asset": "token123",
            "slug": "test",
            "title": "Test Market",
            "outcome": "Yes",
            "price": 0.55,
            "size": 200.0,
            "side": "BUY",
            "proxyWallet": "0xwallet",
            "transactionHash": "0xtx",
            "timestamp": 1700000002
        }
    })";

    RtdsEnvelope env{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(env, json);
    REQUIRE(!ec);
    CHECK(env.type == "trades");
    CHECK(env.payload.slug == "test");
    CHECK(env.payload.price == 0.55);
    CHECK(env.payload.size == 200.0);
}

TEST_CASE("RTDS parse array of envelopes", "[rtds][parse]") {
    std::string json = R"([
        {"type":"trades","payload":{"asset":"t1","slug":"s1","title":"T1","outcome":"Yes","price":0.5,"size":100,"side":"BUY","proxyWallet":"0xa","transactionHash":"0x1","timestamp":1}},
        {"type":"trades","payload":{"asset":"t2","slug":"s2","title":"T2","outcome":"No","price":0.3,"size":50,"side":"SELL","proxyWallet":"0xb","transactionHash":"0x2","timestamp":2}}
    ])";

    std::vector<RtdsEnvelope> envs;
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(envs, json);
    REQUIRE(!ec);
    REQUIRE(envs.size() == 2);
    CHECK(envs[0].payload.slug == "s1");
    CHECK(envs[0].payload.price == 0.5);
    CHECK(envs[1].payload.slug == "s2");
    CHECK(envs[1].payload.side == "SELL");
}

TEST_CASE("RTDS non-trade envelope is skippable", "[rtds][parse]") {
    std::string json = R"({"type":"heartbeat","payload":{}})";

    RtdsEnvelope env{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(env, json);
    REQUIRE(!ec);
    CHECK(env.type == "heartbeat");
    // Consumer should filter by type == "trades"
}

// ============================================================
// Volume calculation (price * size)
// ============================================================

TEST_CASE("RTDS volume calculation", "[rtds]") {
    RtdsTrade trade{};
    trade.price = 0.65;
    trade.size = 1000.0;
    double volume = trade.price * trade.size;
    CHECK(volume == 650.0);
}
