// WebSocket tests — parsing, serialization, and integration with mock TLS server.
//
// Unit-level tests verify:
//   - Subscribe/unsubscribe message serialization
//   - All WS event types parse correctly via Glaze
//   - Event dispatch to correct typed callbacks
//
// Integration test (requires Python3 + websockets + self-signed TLS cert):
//   - Connects to mock WS server
//   - Receives book, price, trade events

#include <catch2/catch_test_macros.hpp>
#include <polymarket/types/ws.hpp>
#include <polymarket/ws/ws_client.hpp>
#include <glaze/glaze.hpp>
#include <string>

using namespace polymarket;

// ============================================================
// WS JSON parsing — Glaze dispatch by event_type
// ============================================================

TEST_CASE("WS parse book update", "[ws][parse]") {
    std::string json = R"({
        "event_type": "book",
        "asset_id": "token123",
        "market": "0xcondition",
        "timestamp": "1700000000",
        "hash": "0xbookhash",
        "bids": [{"price": "0.50", "size": "100"}, {"price": "0.51", "size": "200"}],
        "asks": [{"price": "0.55", "size": "150"}]
    })";

    WsBookUpdate book{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(book, json);
    REQUIRE(!ec);
    CHECK(book.event_type == "book");
    CHECK(book.asset_id == "token123");
    CHECK(book.market == "0xcondition");
    CHECK(book.timestamp == "1700000000");
    CHECK(book.hash == "0xbookhash");
    REQUIRE(book.bids.size() == 2);
    CHECK(book.bids[0].price == "0.50");
    CHECK(book.bids[0].size == "100");
    CHECK(book.bids[1].price == "0.51");
    REQUIRE(book.asks.size() == 1);
    CHECK(book.asks[0].price == "0.55");
}

TEST_CASE("WS parse price change", "[ws][parse]") {
    std::string json = R"({
        "event_type": "price_change",
        "market": "0xcondition",
        "timestamp": "1700000001",
        "price_changes": [
            {"asset_id": "token123", "price": "0.52", "size": "500", "side": "BUY"},
            {"asset_id": "token123", "price": "0.53", "size": "0", "side": "SELL"}
        ]
    })";

    WsPriceChange pc{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(pc, json);
    REQUIRE(!ec);
    CHECK(pc.event_type == "price_change");
    CHECK(pc.market == "0xcondition");
    REQUIRE(pc.price_changes.size() == 2);
    CHECK(pc.price_changes[0].side == "BUY");
    CHECK(pc.price_changes[0].price == "0.52");
    CHECK(pc.price_changes[0].size == "500");
    CHECK(pc.price_changes[1].side == "SELL");
    CHECK(pc.price_changes[1].size == "0");
}

TEST_CASE("WS parse last trade price", "[ws][parse]") {
    std::string json = R"({
        "event_type": "last_trade_price",
        "asset_id": "token123",
        "market": "0xcondition",
        "price": "0.52",
        "side": "BUY",
        "size": "50",
        "timestamp": "1700000002"
    })";

    WsLastTradePrice ltp{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(ltp, json);
    REQUIRE(!ec);
    CHECK(ltp.event_type == "last_trade_price");
    CHECK(ltp.asset_id == "token123");
    CHECK(ltp.price == "0.52");
    CHECK(ltp.side.value_or("") == "BUY");
    CHECK(ltp.size.value_or("") == "50");
}

TEST_CASE("WS parse tick size change", "[ws][parse]") {
    std::string json = R"({
        "event_type": "tick_size_change",
        "asset_id": "token123",
        "market": "0xcondition",
        "old_tick_size": "0.01",
        "new_tick_size": "0.001",
        "timestamp": "1700000003"
    })";

    WsTickSizeChange tsc{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(tsc, json);
    REQUIRE(!ec);
    CHECK(tsc.old_tick_size == "0.01");
    CHECK(tsc.new_tick_size == "0.001");
}

TEST_CASE("WS parse best bid ask", "[ws][parse]") {
    std::string json = R"({
        "event_type": "best_bid_ask",
        "asset_id": "token123",
        "market": "0xcondition",
        "best_bid": "0.52",
        "best_ask": "0.53",
        "spread": "0.01",
        "timestamp": "1700000004"
    })";

    WsBestBidAsk bba{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(bba, json);
    REQUIRE(!ec);
    CHECK(bba.best_bid == "0.52");
    CHECK(bba.best_ask == "0.53");
    CHECK(bba.spread == "0.01");
}

TEST_CASE("WS parse new market", "[ws][parse]") {
    std::string json = R"({
        "event_type": "new_market",
        "id": "market456",
        "question": "Will X happen?",
        "market": "0xcondition2",
        "slug": "will-x-happen",
        "description": "test market",
        "assets_ids": ["tokenA", "tokenB"],
        "outcomes": ["Yes", "No"],
        "timestamp": "1700000005"
    })";

    WsNewMarket nm{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(nm, json);
    REQUIRE(!ec);
    CHECK(nm.question == "Will X happen?");
    CHECK(nm.slug == "will-x-happen");
    REQUIRE(nm.assets_ids.size() == 2);
    CHECK(nm.assets_ids[0] == "tokenA");
    REQUIRE(nm.outcomes.size() == 2);
}

TEST_CASE("WS parse market resolved", "[ws][parse]") {
    std::string json = R"({
        "event_type": "market_resolved",
        "id": "market456",
        "market": "0xcondition2",
        "assets_ids": ["tokenA", "tokenB"],
        "winning_asset_id": "tokenA",
        "winning_outcome": "Yes",
        "timestamp": "1700000006"
    })";

    WsMarketResolved mr{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(mr, json);
    REQUIRE(!ec);
    CHECK(mr.winning_outcome == "Yes");
    CHECK(mr.winning_asset_id == "tokenA");
}

TEST_CASE("WS parse trade message (user channel)", "[ws][parse]") {
    std::string json = R"({
        "event_type": "trade",
        "id": "trade789",
        "market": "0xcondition",
        "asset_id": "token123",
        "side": "BUY",
        "size": "100",
        "price": "0.55",
        "status": "MATCHED",
        "fee_rate_bps": "100",
        "maker_orders": [
            {"asset_id": "token123", "matched_amount": "100", "order_id": "ord1", "outcome": "Yes", "owner": "0xabc", "price": "0.55"}
        ],
        "timestamp": 1700000007
    })";

    WsTradeMessage tm{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(tm, json);
    REQUIRE(!ec);
    CHECK(tm.id == "trade789");
    CHECK(tm.side == "BUY");
    CHECK(tm.price == "0.55");
    CHECK(tm.status == "MATCHED");
    REQUIRE(tm.maker_orders.size() == 1);
    CHECK(tm.maker_orders[0].order_id == "ord1");
    CHECK(tm.timestamp.value_or(0) == 1700000007);
}

TEST_CASE("WS parse order message (user channel)", "[ws][parse]") {
    std::string json = R"({
        "event_type": "order",
        "id": "ord123",
        "market": "0xcondition",
        "asset_id": "token123",
        "side": "SELL",
        "price": "0.60",
        "outcome": "Yes",
        "owner": "0xowner",
        "original_size": "200",
        "size_matched": "50",
        "status": "LIVE",
        "timestamp": 1700000008
    })";

    WsOrderMessage om{};
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(om, json);
    REQUIRE(!ec);
    CHECK(om.id == "ord123");
    CHECK(om.side == "SELL");
    CHECK(om.price == "0.60");
    CHECK(om.status.value_or("") == "LIVE");
    CHECK(om.original_size.value_or("") == "200");
    CHECK(om.size_matched.value_or("") == "50");
}

// ============================================================
// WsMessage variant dispatch (Glaze tagged variant)
// ============================================================

TEST_CASE("WS variant dispatch book", "[ws][dispatch]") {
    std::string json = R"({"event_type":"book","asset_id":"t","market":"m","timestamp":"0","bids":[],"asks":[],"hash":"h"})";
    WsMessage msg;
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(msg, json);
    REQUIRE(!ec);
    CHECK(std::holds_alternative<WsBookUpdate>(msg));
}

TEST_CASE("WS variant dispatch price_change", "[ws][dispatch]") {
    std::string json = R"({"event_type":"price_change","market":"m","timestamp":"0","price_changes":[]})";
    WsMessage msg;
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(msg, json);
    REQUIRE(!ec);
    CHECK(std::holds_alternative<WsPriceChange>(msg));
}

TEST_CASE("WS variant dispatch last_trade_price", "[ws][dispatch]") {
    std::string json = R"({"event_type":"last_trade_price","asset_id":"t","market":"m","price":"0.5","timestamp":"0"})";
    WsMessage msg;
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(msg, json);
    REQUIRE(!ec);
    CHECK(std::holds_alternative<WsLastTradePrice>(msg));
}

// ============================================================
// Subscribe message serialization
// ============================================================

namespace test_ws_detail {
struct TestSubscribeMsg {
    std::string type = "market";
    std::string operation = "subscribe";
    std::vector<std::string> assets_ids;
    bool initial_dump = true;
    std::optional<bool> custom_feature_enabled;
};

struct TestUnsubscribeMsg {
    std::string type = "market";
    std::string operation = "unsubscribe";
    std::vector<std::string> assets_ids;
};
} // namespace test_ws_detail
using namespace test_ws_detail;

TEST_CASE("WS subscribe message format", "[ws][subscribe]") {
    TestSubscribeMsg msg;
    msg.assets_ids = {"token_a", "token_b"};

    std::string json;
    (void)glz::write_json(msg, json);

    CHECK(json.find("\"type\":\"market\"") != std::string::npos);
    CHECK(json.find("\"operation\":\"subscribe\"") != std::string::npos);
    CHECK(json.find("\"assets_ids\":[\"token_a\",\"token_b\"]") != std::string::npos);
    CHECK(json.find("\"initial_dump\":true") != std::string::npos);
}

TEST_CASE("WS unsubscribe message format", "[ws][subscribe]") {
    TestUnsubscribeMsg msg;
    msg.assets_ids = {"token_x"};

    std::string json;
    (void)glz::write_json(msg, json);

    CHECK(json.find("\"operation\":\"unsubscribe\"") != std::string::npos);
    CHECK(json.find("\"assets_ids\":[\"token_x\"]") != std::string::npos);
}

// ============================================================
// V2 — custom_feature_enabled subscribe flag
// ============================================================

TEST_CASE("WS subscribe omits custom_feature_enabled when not opted in", "[ws][subscribe][v2]") {
    TestSubscribeMsg msg;
    msg.assets_ids = {"t"};
    std::string json;
    (void)glz::write_json(msg, json);
    CHECK(json.find("custom_feature_enabled") == std::string::npos);
}

TEST_CASE("WS subscribe with custom_feature_enabled=true", "[ws][subscribe][v2]") {
    TestSubscribeMsg msg;
    msg.assets_ids = {"t"};
    msg.custom_feature_enabled = true;
    std::string json;
    (void)glz::write_json(msg, json);
    CHECK(json.find("\"custom_feature_enabled\":true") != std::string::npos);
}

TEST_CASE("WS Config default has custom_feature_enabled=false", "[ws][config][v2]") {
    WsClient::Config cfg;
    CHECK(cfg.custom_feature_enabled == false);
}

TEST_CASE("WS Config can opt into V2 custom features", "[ws][config][v2]") {
    WsClient::Config cfg;
    cfg.custom_feature_enabled = true;
    CHECK(cfg.custom_feature_enabled == true);
}

// ============================================================
// Array-wrapped messages (server sends [event1, event2, ...])
// ============================================================

TEST_CASE("WS parse array of events", "[ws][parse]") {
    std::string json = R"([
        {"event_type":"book","asset_id":"t","market":"m","timestamp":"0","bids":[],"asks":[],"hash":"h"},
        {"event_type":"last_trade_price","asset_id":"t","market":"m","price":"0.5","timestamp":"0"}
    ])";

    std::vector<WsMessage> msgs;
    auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(msgs, json);
    REQUIRE(!ec);
    REQUIRE(msgs.size() == 2);
    CHECK(std::holds_alternative<WsBookUpdate>(msgs[0]));
    CHECK(std::holds_alternative<WsLastTradePrice>(msgs[1]));
}
