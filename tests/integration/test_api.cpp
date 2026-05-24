// Integration tests against Python mock server.
// Start mock: python3 tests/fixtures/mock_server.py 18080
// Then run:   ./test_api

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <polymarket/gamma/gamma_client.hpp>
#include <polymarket/clob/clob_client.hpp>
#include <polymarket/clob/authenticated_client.hpp>
#include <polymarket/data/data_client.hpp>
#include <polymarket/http_client.hpp>

#include <cstdlib>
#include <thread>
#include <chrono>
#include <csignal>
#include <unistd.h>

using namespace polymarket;

// Shared mock server — one per test run
static pid_t g_mock_pid = 0;
static int g_mock_port = 18080;
static std::string g_mock_url;

static void start_mock() {
    if (g_mock_pid) return;
    g_mock_port = 18080 + (std::rand() % 100);
    g_mock_url = "http://127.0.0.1:" + std::to_string(g_mock_port);

    g_mock_pid = fork();
    if (g_mock_pid == 0) {
        execlp("python3", "python3", "tests/fixtures/mock_server.py",
               std::to_string(g_mock_port).c_str(), nullptr);
        _exit(1);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
}

static void stop_mock() {
    if (g_mock_pid > 0) { kill(g_mock_pid, SIGTERM); g_mock_pid = 0; }
}

struct MockFixture {
    MockFixture() { start_mock(); }
    ~MockFixture() {}  // keep server alive for all tests
};

// Cleanup at program exit
static struct MockCleanup { ~MockCleanup() { stop_mock(); } } g_cleanup;

// === CLOB ===

TEST_CASE_METHOD(MockFixture, "CLOB midpoint", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto mid = clob.midpoint("test_token");
    REQUIRE(mid.has_value());
    REQUIRE(mid->mid == "0.65");
}

TEST_CASE_METHOD(MockFixture, "CLOB spread", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto spread = clob.spread("test_token");
    REQUIRE(spread.has_value());
    REQUIRE(spread->spread == "0.02");
}

TEST_CASE_METHOD(MockFixture, "CLOB tick_size", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto ts = clob.tick_size("test_token");
    REQUIRE(ts.has_value());
    REQUIRE(ts->minimum_tick_size == 0.01);
}

TEST_CASE_METHOD(MockFixture, "CLOB neg_risk", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto nr = clob.neg_risk("test_token");
    REQUIRE(nr.has_value());
    REQUIRE(nr->neg_risk == false);
}

TEST_CASE_METHOD(MockFixture, "CLOB fee_rate", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto fr = clob.fee_rate("test_token");
    REQUIRE(fr.has_value());
    REQUIRE(fr->base_fee == 0);
}

TEST_CASE_METHOD(MockFixture, "CLOB book", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto book = clob.book("test_token");
    REQUIRE(book.has_value());
    REQUIRE(book->bids.size() == 2);
    REQUIRE(book->asks.size() == 2);
    REQUIRE(book->bids[0].price == "0.64");
}

TEST_CASE_METHOD(MockFixture, "CLOB cache works", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto ts1 = clob.tick_size("test_token");
    REQUIRE(ts1.has_value());
    auto ts2 = clob.tick_size("test_token"); // from cache
    REQUIRE(ts2.has_value());
    REQUIRE(ts2->minimum_tick_size == ts1->minimum_tick_size);
}

TEST_CASE_METHOD(MockFixture, "CLOB ok and server_time", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto ok = clob.ok();
    REQUIRE(ok.has_value());
    auto t = clob.server_time();
    REQUIRE(t.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB price with side", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto p = clob.price("test_token", Side::Buy);
    REQUIRE(p.has_value());
    REQUIRE(p->price == "0.65");
}

TEST_CASE_METHOD(MockFixture, "CLOB last_trade_price", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto ltp = clob.last_trade_price("test_token");
    REQUIRE(ltp.has_value());
    REQUIRE(ltp->price == "0.65");
}

TEST_CASE_METHOD(MockFixture, "CLOB clear_cache", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    // Populate caches
    clob.tick_size("test_token");
    clob.neg_risk("test_token");
    clob.fee_rate("test_token");
    // clear them
    clob.clear_cache();
    // Still works after clear
    auto ts = clob.tick_size("test_token");
    REQUIRE(ts.has_value());
}

// === V2 — GET /version protocol detection ===

TEST_CASE_METHOD(MockFixture, "CLOB get_protocol_version returns server version", "[integration][clob][v2]") {
    ClobClient clob(g_mock_url);
    auto v = clob.get_protocol_version();
    REQUIRE(v.has_value());
    REQUIRE(*v == 2);
}

TEST_CASE_METHOD(MockFixture, "CLOB is_v2 returns true against V2 mock", "[integration][clob][v2]") {
    ClobClient clob(g_mock_url);
    REQUIRE(clob.is_v2() == true);
}

TEST_CASE_METHOD(MockFixture, "CLOB get_protocol_version caches the result", "[integration][clob][v2]") {
    ClobClient clob(g_mock_url);
    auto v1 = clob.get_protocol_version();
    auto v2 = clob.get_protocol_version();
    REQUIRE(v1.has_value());
    REQUIRE(v2.has_value());
    REQUIRE(*v1 == *v2);
}

TEST_CASE_METHOD(MockFixture, "CLOB batch midpoints", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.midpoints({"111", "222"});
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
}

TEST_CASE_METHOD(MockFixture, "CLOB batch spreads", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.spreads({"111", "222"});
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
}

TEST_CASE_METHOD(MockFixture, "CLOB batch books", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.books({"111"});
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
}

TEST_CASE_METHOD(MockFixture, "CLOB batch last_trades_prices", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.last_trades_prices({"111", "222"});
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
}

TEST_CASE_METHOD(MockFixture, "CLOB prices batch POST", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.prices({{"111", Side::Buy}, {"222", Side::Sell}});
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB all_prices GET", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.all_prices();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB get_markets page", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    // Pass a cursor so mock server routes to CLOB paginated handler
    // (same server serves both Gamma array and CLOB Page; cursor distinguishes them)
    auto result = clob.get_markets("LTE=");
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
}

TEST_CASE_METHOD(MockFixture, "CLOB get_market by condition_id", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.get_market("0xabcdef");
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB get_sampling_markets", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.get_sampling_markets();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB get_simplified_markets", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.get_simplified_markets();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB get_sampling_simplified_markets", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.get_sampling_simplified_markets();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "CLOB price_history", "[integration][clob]") {
    ClobClient clob(g_mock_url);
    auto result = clob.price_history("test_token", PriceHistoryInterval::OneDay);
    REQUIRE(result.has_value());
    REQUIRE(!result->history.empty());
    REQUIRE(result->history[0].t == 1711900800000LL);
    REQUIRE(result->history[0].p == Catch::Approx(0.65));
}

// === Data ===

TEST_CASE_METHOD(MockFixture, "Data leaderboard", "[integration][data]") {
    DataClient data(g_mock_url);
    auto lb = data.leaderboard(5);
    REQUIRE(lb.has_value());
    REQUIRE(lb->size() == 2);
    REQUIRE((*lb)[0].rank == "1");
    REQUIRE((*lb)[0].vol == 500000);
}

TEST_CASE_METHOD(MockFixture, "Data trades", "[integration][data]") {
    DataClient data(g_mock_url);
    auto trades = data.trades({}, {}, {}, 10);
    REQUIRE(trades.has_value());
    REQUIRE(trades->size() == 1);
    REQUIRE((*trades)[0].side == "BUY");
}

TEST_CASE_METHOD(MockFixture, "Data health", "[integration][data]") {
    DataClient data(g_mock_url);
    auto h = data.health();
    REQUIRE(h.has_value());
    REQUIRE(*h == "OK");
}

TEST_CASE_METHOD(MockFixture, "Data leaderboard fields", "[integration][data]") {
    DataClient data(g_mock_url);
    auto lb = data.leaderboard(5);
    REQUIRE(lb.has_value());
    REQUIRE(lb->size() == 2);
    REQUIRE((*lb)[0].rank == "1");
    REQUIRE((*lb)[0].vol == 500000);
    REQUIRE((*lb)[0].pnl == 50000);
    REQUIRE((*lb)[0].userName.has_value());
    REQUIRE(*(*lb)[0].userName == "Alice");
    REQUIRE((*lb)[0].xUsername.has_value());
    REQUIRE((*lb)[0].verifiedBadge.has_value());
    REQUIRE(*(*lb)[0].verifiedBadge == true);
}

TEST_CASE_METHOD(MockFixture, "Data positions", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.positions("0xaaa111", {}, 5);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    auto& p = (*result)[0];
    REQUIRE(p.conditionId == "0xcond1");
    REQUIRE(p.size == 100.0);
    REQUIRE(p.avgPrice == 0.65);
    REQUIRE(p.curPrice == 0.70);
    REQUIRE(p.cashPnl == 5.0);
    REQUIRE(p.redeemable == false);
    REQUIRE(p.negativeRisk == false);
    REQUIRE(p.outcome.has_value());
    REQUIRE(*p.outcome == "Yes");
    REQUIRE(p.title.has_value());
    REQUIRE(p.eventId.has_value());
    REQUIRE(*p.eventId == "event1");
}

TEST_CASE_METHOD(MockFixture, "Data closed_positions", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.closed_positions("0xaaa111", 3);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    auto& p = (*result)[0];
    REQUIRE(p.conditionId == "0xcond2");
    REQUIRE(p.avgPrice == 0.30);
    REQUIRE(p.realizedPnl == 70.0);
    REQUIRE(p.timestamp == 1711900800);
    REQUIRE(p.outcome.has_value());
    REQUIRE(*p.outcome == "Yes");
}

TEST_CASE_METHOD(MockFixture, "Data activity", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.activity("0xaaa111", 5);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    auto& a = (*result)[0];
    REQUIRE(a.type == "BUY");
    REQUIRE(a.size == 100.0);
    REQUIRE(a.usdcSize == 65.0);
    REQUIRE(a.price.has_value());
    REQUIRE(*a.price == 0.65);
    REQUIRE(a.side.has_value());
    REQUIRE(*a.side == "BUY");
    REQUIRE(a.title.has_value());
}

TEST_CASE_METHOD(MockFixture, "Data holders", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.holders("0xcond1", 0, 5);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    auto& th = (*result)[0];
    REQUIRE(th.token == "token1");
    REQUIRE(th.holders.size() == 2);
    REQUIRE(th.holders[0].amount == 100.0);
    REQUIRE(th.holders[0].name.has_value());
    REQUIRE(*th.holders[0].name == "Alice");
}

TEST_CASE_METHOD(MockFixture, "Data value", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.value("0xaaa111");
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    REQUIRE((*result)[0].value == 70000.0);
    REQUIRE((*result)[0].user == "0xaaa111");
}

TEST_CASE_METHOD(MockFixture, "Data traded", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.traded("0xaaa111");
    REQUIRE(result.has_value());
    REQUIRE(result->traded == 42);
    REQUIRE(result->user == "0xaaa111");
}

TEST_CASE_METHOD(MockFixture, "Data open_interest", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.open_interest("0xcond1");
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
    REQUIRE((*result)[0].market == "token1");
    REQUIRE((*result)[0].value == 50000.0);
}

TEST_CASE_METHOD(MockFixture, "Data live_volume", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.live_volume("event1");
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    REQUIRE((*result)[0].total == 100000.0);
    REQUIRE((*result)[0].markets.size() == 2);
    REQUIRE((*result)[0].markets[0].market == "token1");
    REQUIRE((*result)[0].markets[0].value == 60000.0);
}

TEST_CASE_METHOD(MockFixture, "Data builder_leaderboard", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.builder_leaderboard(3);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
    REQUIRE((*result)[0].rank == "1");
    REQUIRE((*result)[0].volume == 5000000.0);
    REQUIRE((*result)[0].name.has_value());
    REQUIRE(*(*result)[0].name == "Builder One");
}

TEST_CASE_METHOD(MockFixture, "Data builder_volume", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.builder_volume("0xbuilder1");
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 2);
    REQUIRE((*result)[0].date == "2024-03-01");
    REQUIRE((*result)[0].volume == 1000000.0);
}

TEST_CASE_METHOD(MockFixture, "Data trades fields", "[integration][data]") {
    DataClient data(g_mock_url);
    auto result = data.trades({}, {}, {}, 10);
    REQUIRE(result.has_value());
    REQUIRE(result->size() == 1);
    auto& t = (*result)[0];
    REQUIRE(t.side == "BUY");
    REQUIRE(t.size == 100.0);
    REQUIRE(t.price == 0.65);
    REQUIRE(t.timestamp == 1711900800);
    REQUIRE(t.title.has_value());
    REQUIRE(*t.title == "Will BTC hit 100k?");
    REQUIRE(t.outcome.has_value());
    REQUIRE(*t.outcome == "Yes");
}

// === Gamma ===
// Gamma market mock uses camelCase keys matching the real Polymarket API.
// Covers: id, question, slug, active, closed, archived, acceptingOrders, negRisk,
// conditionId, spread, bestBid, bestAsk, volume/liquidity fields, timestamps, tags, etc.

TEST_CASE_METHOD(MockFixture, "Gamma get_markets returns list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    auto& m = result->data[0];
    REQUIRE(std::string(m.id) == "12345");
    REQUIRE(std::string(m.question) == "Will BTC hit 100k?");
    REQUIRE(std::string(m.slug) == "btc-100k");
}

TEST_CASE_METHOD(MockFixture, "Gamma market boolean flags", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& m = result->data[0];
    REQUIRE(m.active() == true);
    REQUIRE(m.closed() == false);
    REQUIRE(m.archived() == false);
    // camelCase flags
    REQUIRE(m.accepting_orders() == true);
    REQUIRE(m.neg_risk() == false);
    REQUIRE(m.enable_order_book() == true);
}

TEST_CASE_METHOD(MockFixture, "Gamma market camelCase fields parsed", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& m = result->data[0];
    // conditionId, description, category, orderPriceMinTickSize, volumeNum
    REQUIRE(!m.condition_id.empty());
    REQUIRE(!m.description.empty());
    REQUIRE(!m.category.empty());
    REQUIRE(m.order_price_min_tick_size == Catch::Approx(0.01));
    REQUIRE(m.volume_num == Catch::Approx(5000000.0));
    REQUIRE(m.liquidity_num == Catch::Approx(1000000.0));
    REQUIRE(m.spread == Catch::Approx(0.02));
    REQUIRE(m.best_bid == Catch::Approx(0.64));
    REQUIRE(m.best_ask == Catch::Approx(0.66));
    REQUIRE(m.last_trade_price == Catch::Approx(0.65));
    REQUIRE(!m.clob_token_ids.empty());
    REQUIRE(!m.end_date.empty());
    REQUIRE(!m.start_date.empty());
}

TEST_CASE_METHOD(MockFixture, "Gamma market spread", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& m = result->data[0];
    // "spread" is a single-word lowercase key → maps correctly
    REQUIRE(m.spread == 0.02);
}

TEST_CASE_METHOD(MockFixture, "Gamma market outcomes string", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& m = result->data[0];
    // "outcomes" key maps to m.outcomes (JSON-encoded array string)
    REQUIRE(!m.outcomes.empty());
    REQUIRE(m.outcomes.find("Yes") != std::string_view::npos);
}

TEST_CASE_METHOD(MockFixture, "Gamma market tags", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& m = result->data[0];
    REQUIRE(m.tags.size() == 1);
    REQUIRE(m.tags[0].id == 1);
    REQUIRE(std::string(m.tags[0].label) == "Crypto");
    REQUIRE(std::string(m.tags[0].slug) == "crypto");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market by id succeeds", "[integration][gamma]") {
    // Mock returns a paginated-response object for /markets/{id}.
    // Parser reads it as a market object, skips unknown fields, succeeds.
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market("12345");
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market_by_slug succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market_by_slug("btc-100k");
    REQUIRE(result.has_value());
}

// === Gamma — Events ===

TEST_CASE_METHOD(MockFixture, "Gamma get_events returns list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events();
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma event basic fields", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& ev = result->data[0];
    REQUIRE(std::string(ev.id) == "1");
    REQUIRE(std::string(ev.slug) == "btc-event");
    REQUIRE(std::string(ev.title) == "Test Event");
    REQUIRE(ev.flag(GammaEvent::F_ACTIVE));
    REQUIRE(!ev.flag(GammaEvent::F_CLOSED));
    REQUIRE(ev.volume == 1000000.0);
    REQUIRE(ev.liquidity == 500000.0);
}

TEST_CASE_METHOD(MockFixture, "Gamma event has nested markets", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& ev = result->data[0];
    REQUIRE(ev.markets.size() == 1);
    REQUIRE(std::string(ev.markets[0].id) == "12345");
}

TEST_CASE_METHOD(MockFixture, "Gamma event has nested tags", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events();
    REQUIRE(result.has_value());
    REQUIRE(!result->data.empty());
    auto& ev = result->data[0];
    REQUIRE(ev.tags.size() == 1);
    REQUIRE(std::string(ev.tags[0].label) == "Crypto");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_event by id succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_event("1");
    REQUIRE(result.has_value());
    REQUIRE(std::string(result->data.id) == "1");
    REQUIRE(std::string(result->data.slug) == "btc-event");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_event_by_slug succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_event_by_slug("btc-event");
    REQUIRE(result.has_value());
    REQUIRE(std::string(result->data.slug) == "btc-event");
}

// === Gamma — Tags ===

TEST_CASE_METHOD(MockFixture, "Gamma get_tags returns list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_tags();
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    REQUIRE(result->data[0].id == 1);
    REQUIRE(std::string(result->data[0].label) == "Crypto");
    REQUIRE(std::string(result->data[0].slug) == "crypto");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_tag by id succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_tag(1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.id == 1);
    REQUIRE(std::string(result->data.label) == "Crypto");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_tag_by_slug succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_tag_by_slug("crypto");
    REQUIRE(result.has_value());
    REQUIRE(std::string(result->data.slug) == "crypto");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market_tags succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market_tags("12345");
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    REQUIRE(std::string(result->data[0].label) == "Crypto");
}

// === Gamma — Series ===

TEST_CASE_METHOD(MockFixture, "Gamma get_series returns list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series();
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    REQUIRE(std::string(result->data[0].id) == "series1");
    REQUIRE(std::string(result->data[0].slug) == "btc-series");
    REQUIRE(std::string(result->data[0].title) == "BTC Series");
    REQUIRE(result->data[0].active == true);
    REQUIRE(result->data[0].volume == 5000000.0);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_series_by_id succeeds", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series_by_id("series1");
    REQUIRE(result.has_value());
    REQUIRE(std::string(result->data.id) == "series1");
    REQUIRE(result->data.liquidity == 2000000.0);
}

// === Gamma — Teams ===

TEST_CASE_METHOD(MockFixture, "Gamma get_teams returns list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_teams();
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    REQUIRE(result->data[0].id == 1);
    REQUIRE(std::string(result->data[0].name) == "Lakers");
    REQUIRE(std::string(result->data[0].league) == "NBA");
    REQUIRE(std::string(result->data[0].abbreviation) == "LAL");
}

// === Gamma — Sports ===

TEST_CASE_METHOD(MockFixture, "Gamma get_sports returns string", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_sports();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_sports_market_types returns string", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_sports_market_types();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events_by_slugs initializer_list", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events_by_slugs({"btc-event"});
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events_by_slugs vector", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    std::vector<std::string> slugs = {"btc-event"};
    auto result = gamma.get_events_by_slugs(slugs);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

// === Gamma — Auto-pagination and streaming ===

TEST_CASE_METHOD(MockFixture, "Gamma for_each_event visits all events", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_event({}, [&](const GammaEvent& ev) {
        ++count;
        (void)ev;
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events_where matching predicate", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events_where({}, [](const GammaEvent& ev) {
        return ev.flag(GammaEvent::F_ACTIVE);
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events_where rejecting predicate", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events_where({}, [](const GammaEvent& ev) {
        return ev.flag(GammaEvent::F_CLOSED);  // closed=false → no match
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.empty());
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_market visits all markets", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_market({}, [&](const GammaMarket& m) {
        ++count;
        (void)m;
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_market early stop", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_market({}, [&](const GammaMarket& m) -> bool {
        ++count;
        (void)m;
        return false;  // stop after first
    });
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_all_markets single page", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_all_markets({});
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
    REQUIRE(std::string(result->data[0].id) == "12345");
}

TEST_CASE_METHOD(MockFixture, "Gamma get_markets_where matching predicate", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets_where({}, [](const GammaMarket& m) {
        return m.active();
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_markets_where rejecting predicate", "[integration][gamma]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets_where({}, [](const GammaMarket& m) {
        return m.closed();  // "closed" is false → no match
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.empty());
}

// === Error handling ===

TEST_CASE("Connection refused returns error", "[integration][error]") {
    ClobClient clob("http://127.0.0.1:19999");
    auto result = clob.midpoint("test");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "HTTP 404 returns status error", "[integration][error]") {
    // /tags/{id}/related-tags is not handled by mock → 404
    // Use GammaClient::get_related_tags_by_id which calls GET /tags/{id}/related-tags
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_related_tags_by_id("nonexistent");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_status());
    REQUIRE(result.error().status_code() == 404);
}

// === Authenticated CLOB ===

static AuthenticatedClobClient make_auth_clob() {
    // Hardhat test key — valid secp256k1 key
    Signer signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
    Credentials creds{
        .apiKey     = "00000000-0000-0000-0000-000000000000",
        .secret     = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=",
        .passphrase = "test",
    };
    // 20-byte proxy: 40 hex chars
    return AuthenticatedClobClient(signer, creds, "0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266",
                                   137, g_mock_url);
}

TEST_CASE_METHOD(MockFixture, "AuthCLOB cancel_all",
                 "[integration][auth_clob]") {
    auto clob = make_auth_clob();
    auto result = clob.cancel_all();
    REQUIRE(result.has_value());
    REQUIRE(!result->canceled.empty());
    REQUIRE(result->canceled[0] == "order1");
}

TEST_CASE_METHOD(MockFixture, "AuthCLOB get_orders",
                 "[integration][auth_clob]") {
    auto clob = make_auth_clob();
    auto result = clob.get_orders();
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "AuthCLOB cancel_order",
                 "[integration][auth_clob]") {
    auto clob = make_auth_clob();
    auto result = clob.cancel_order("test-order-123");
    REQUIRE(result.has_value());
}

// === HttpClient direct ===

TEST_CASE_METHOD(MockFixture, "HttpClient PUT",
                 "[integration][http_client]") {
    HttpClient http(g_mock_url);
    auto result = http.put("midpoint", "{}");
    // Mock do_PUT returns {"ok": true} with 200
    REQUIRE(result.has_value());
}

TEST_CASE_METHOD(MockFixture, "HttpClient GET with leading slash removes prefix",
                 "[integration][http_client]") {
    HttpClient http(g_mock_url);
    auto result = http.get("/midpoint", {}, {});
    REQUIRE(result.has_value());
}

// === Gamma — Multi-page pagination ===
// With limit=1, the first page is full (count==limit), so the loop continues
// and increments offset/pages then sleeps. The second request returns [] → break.

TEST_CASE_METHOD(MockFixture, "Gamma get_all_events multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_all_events({}, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_event multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_event({}, [&](const GammaEvent&) { ++count; }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events_where multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_events_where({}, [](const GammaEvent& ev) {
        return ev.flag(GammaEvent::F_ACTIVE);
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_all_markets multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_all_markets({}, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_market multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_market({}, [&](const GammaMarket&) { ++count; }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_markets_where multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_markets_where({}, [](const GammaMarket& m) {
        return m.active();
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(result->data.size() == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_market bool-fn multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_market({}, [&](const GammaMarket&) -> bool {
        ++count;
        return true;
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

TEST_CASE_METHOD(MockFixture, "Gamma for_each_event bool-fn multi-page",
                 "[integration][gamma][pagination]") {
    GammaClient gamma(g_mock_url);
    int count = 0;
    auto result = gamma.for_each_event({}, [&](const GammaEvent&) -> bool {
        ++count;
        return true;  // always continue
    }, 1, 1);
    REQUIRE(result.has_value());
    REQUIRE(count == 1);
}

// ============================================================
// Error paths for gamma_client.hpp get_array / get_one
//
// Mock server returns bad data when slug / order / id contain "_err_<type>" prefix.
// ============================================================

// --- get_array<GammaEvent> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_events parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    EventsFilter f;
    f.slug = {"_err_parse"};
    auto result = gamma.get_events(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events non-array JSON",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    EventsFilter f;
    f.slug = {"_err_nonarray"};
    auto result = gamma.get_events(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_events non-object elements",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    EventsFilter f;
    f.slug = {"_err_nonobj_elem"};
    auto result = gamma.get_events(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_array<GammaMarket> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_markets parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    MarketsFilter f;
    f.slug = {"_err_parse"};
    auto result = gamma.get_markets(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_markets non-array JSON",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    MarketsFilter f;
    f.slug = {"_err_nonarray"};
    auto result = gamma.get_markets(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_markets non-object elements",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    MarketsFilter f;
    f.slug = {"_err_nonobj_elem"};
    auto result = gamma.get_markets(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_array<GammaTag> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_market_tags parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market_tags("_err_parse");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market_tags non-array",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market_tags("_err_nonarray");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market_tags non-object element",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market_tags("_err_nonobj_elem");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_tags parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    TagsFilter f;
    f.order = "_err_parse";
    auto result = gamma.get_tags(f);
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_one<GammaEvent> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_event parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_event("_err_parse");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_event non-object",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_event("_err_nonobject");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_one<GammaMarket> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_market parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market("_err_parse");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_market non-object",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_market("_err_nonobject");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_one<GammaSeries> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_series_by_id parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series_by_id("_err_parse");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_series_by_id non-object",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series_by_id("_err_nonobject");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_one<GammaTag> error paths ---

TEST_CASE_METHOD(MockFixture, "Gamma get_tag_by_slug parse error",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_tag_by_slug("_err_parse");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_tag_by_slug non-object",
                 "[integration][gamma][error_path]") {
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_tag_by_slug("_err_nonobject");
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_array<GammaSeries> error paths (via /test-set-error injection) ---

static void set_next_error(const std::string& path, const std::string& err) {
    HttpClient setup(g_mock_url);
    auto body = R"({"path":")" + path + R"(","err":")" + err + R"("})";
    setup.post("test-set-error", body);
}

TEST_CASE_METHOD(MockFixture, "Gamma get_series parse error",
                 "[integration][gamma][error_path]") {
    set_next_error("/series", "parse");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_series non-array",
                 "[integration][gamma][error_path]") {
    set_next_error("/series", "nonarray");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_series non-obj-elem",
                 "[integration][gamma][error_path]") {
    set_next_error("/series", "nonobj_elem");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_series();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

// --- get_array<GammaTeam> error paths (via /test-set-error injection) ---

TEST_CASE_METHOD(MockFixture, "Gamma get_teams parse error",
                 "[integration][gamma][error_path]") {
    set_next_error("/teams", "parse");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_teams();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_teams non-array",
                 "[integration][gamma][error_path]") {
    set_next_error("/teams", "nonarray");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_teams();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}

TEST_CASE_METHOD(MockFixture, "Gamma get_teams non-obj-elem",
                 "[integration][gamma][error_path]") {
    set_next_error("/teams", "nonobj_elem");
    GammaClient gamma(g_mock_url);
    auto result = gamma.get_teams();
    REQUIRE(!result.has_value());
    REQUIRE(result.error().is_internal());
}
