// Polymarket C++ SDK — JSON deserialization benchmarks
// Mirrors Rust SDK benches/deserialize_clob.rs
//
// Measures simdjson parsing throughput for all CLOB/Gamma response types.
// Uses nanobench (header-only, precise).

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <polymarket/json/parse.hpp>
#include <polymarket/gamma/gamma_client.hpp>
#include <polymarket/types/api.hpp>
#include <polymarket/types/book.hpp>
#include <polymarket/types/gamma.hpp>
#include <polymarket/core/arena.hpp>
#include <simdjson.h>
#include <string>

using namespace polymarket;
using namespace polymarket::json;

// ============================================================
// Realistic JSON fixtures (same pattern as Rust SDK benchmarks)
// ============================================================

static const std::string JSON_MIDPOINT = R"({"mid":"0.5500"})";

static const std::string JSON_PRICE = R"({"price":"0.55"})";

static const std::string JSON_SPREAD = R"({"spread":"0.10"})";

static const std::string JSON_TICK_SIZE = R"({"minimum_tick_size":0.01})";

static const std::string JSON_NEG_RISK = R"({"neg_risk":false})";

static const std::string JSON_FEE_RATE = R"({"base_fee":0})";

static const std::string JSON_LAST_TRADE = R"({"price":"0.36","side":"BUY"})";

static const std::string JSON_ORDERBOOK_1 = R"({
    "market":"0xd6e07e6628ec782b76d0fbd40a956f95c459522fb5c20c45c4ce10e4ae1a038a",
    "asset_id":"1019325769262053296075188739528039466926258304502431206731592204444229471998",
    "timestamp":"1774713759782",
    "hash":"abaac852ef9dd438cd1f700163b5a98703f68b79",
    "bids":[{"price":"0.50","size":"100.00"}],
    "asks":[{"price":"0.51","size":"150.00"}],
    "min_order_size":"5","tick_size":"0.01","neg_risk":false,"last_trade_price":"0.50"
})";

static const std::string JSON_ORDERBOOK_10 = R"({
    "market":"0xd6e07e6628ec782b76d0fbd40a956f95c459522fb5c20c45c4ce10e4ae1a038a",
    "asset_id":"1019325769262053296075188739528039466926258304502431206731592204444229471998",
    "timestamp":"1774713759782",
    "hash":"abaac852ef9dd438cd1f700163b5a98703f68b79",
    "bids":[
        {"price":"0.50","size":"100"},{"price":"0.49","size":"200"},
        {"price":"0.48","size":"150"},{"price":"0.47","size":"80"},
        {"price":"0.46","size":"50"},{"price":"0.45","size":"300"},
        {"price":"0.44","size":"120"},{"price":"0.43","size":"90"},
        {"price":"0.42","size":"60"},{"price":"0.41","size":"40"}
    ],
    "asks":[
        {"price":"0.51","size":"150"},{"price":"0.52","size":"100"},
        {"price":"0.53","size":"200"},{"price":"0.54","size":"75"},
        {"price":"0.55","size":"120"},{"price":"0.56","size":"90"},
        {"price":"0.57","size":"60"},{"price":"0.58","size":"40"},
        {"price":"0.59","size":"30"},{"price":"0.60","size":"20"}
    ],
    "min_order_size":"5","tick_size":"0.01","neg_risk":false,"last_trade_price":"0.50"
})";

static const std::string JSON_GAMMA_MARKET = R"({
    "id":"1237864","question":"Counter-Strike: Acend vs Bebop","conditionId":"0xa6d544024ed0b1de9e0cd6c0327a7c18a872e5875f40ceafb61937bccd43f248",
    "slug":"cs2-ace1-bbp","resolutionSource":"https://sofascore.com","endDate":"2026-01-23T18:30:00Z",
    "liquidity":"1101.96","startDate":"2026-01-22T00:01:27Z","image":"https://img.png","icon":"https://icon.png",
    "description":"Match description","outcomes":"[\"Acend\",\"Bebop\"]","outcomePrices":"[\"1\",\"0\"]",
    "volume":"9999.99","active":true,"closed":true,"marketMakerAddress":"","createdAt":"2026-01-22T00:00:11Z",
    "updatedAt":"2026-01-25T00:21:37Z","new":false,"featured":false,"submitted_by":"0x91430CaD2d3975766499717fA0D66A78D814E5c5",
    "archived":false,"resolvedBy":"0x65070BE91477460D8A7AeEb94ef92fe056C2f2A7","restricted":true,
    "groupItemTitle":"Match Winner","questionID":"0x432ea6aab86e58e5413a12dc5b66a40cd5dfc82d85aec8ea006016008c565ded",
    "enableOrderBook":true,"orderPriceMinTickSize":0.001,"orderMinSize":5,
    "volumeNum":9999.995,"liquidityNum":1101.96,"volume24hr":9999.99,"volume1wk":9999.99,
    "clobTokenIds":"[\"139153\",\"527916\"]","acceptingOrders":false,"negRisk":false,
    "spread":null,"bestBid":null,"bestAsk":null,"lastTradePrice":null
})";

static const std::string JSON_GAMMA_ARRAY_10 = []{
    std::string s = "[";
    for (int i = 0; i < 10; ++i) { if (i) s += ','; s += JSON_GAMMA_MARKET; }
    s += ']'; return s;
}();
static const std::string JSON_GAMMA_ARRAY_100 = []{
    std::string s = "[";
    for (int i = 0; i < 100; ++i) { if (i) s += ','; s += JSON_GAMMA_MARKET; }
    s += ']'; return s;
}();

static const std::string JSON_GAMMA_ARRAY_200 = []{
    std::string s = "[";
    for (int i = 0; i < 200; ++i) { if (i) s += ','; s += JSON_GAMMA_MARKET; }
    s += ']'; return s;
}();
static const std::string JSON_GAMMA_ARRAY_500 = []{
    std::string s = "[";
    for (int i = 0; i < 500; ++i) { if (i) s += ','; s += JSON_GAMMA_MARKET; }
    s += ']'; return s;
}();
static const std::string JSON_GAMMA_ARRAY_1000 = []{
    std::string s = "[";
    for (int i = 0; i < 1000; ++i) { if (i) s += ','; s += JSON_GAMMA_MARKET; }
    s += ']'; return s;
}();

// ============================================================
// On-Demand parsers (CLOB responses — small, predictable)
// ============================================================

static simdjson::error_code parse_midpoint(simdjson::ondemand::document& doc, MidpointResponse& r) {
    simdjson::ondemand::object obj; auto e = doc.get_object().get(obj); if (e) return e;
    return get_string(obj, "mid", r.mid);
}

static simdjson::error_code parse_tick(simdjson::ondemand::document& doc, TickSizeResponse& r) {
    simdjson::ondemand::object obj; auto e = doc.get_object().get(obj); if (e) return e;
    return get_double(obj, "minimum_tick_size", r.minimum_tick_size);
}

static simdjson::error_code parse_neg_risk(simdjson::ondemand::document& doc, NegRiskResponse& r) {
    simdjson::ondemand::object obj; auto e = doc.get_object().get(obj); if (e) return e;
    return get_bool(obj, "neg_risk", r.neg_risk);
}

static simdjson::error_code parse_book(simdjson::ondemand::document& doc, OrderBookSummary& book) {
    simdjson::ondemand::object obj;
    auto e = doc.get_object().get(obj); if (e) return e;
    if ((e = get_string(obj, "market", book.market))) return e;
    if ((e = get_string(obj, "asset_id", book.asset_id))) return e;
    if ((e = get_string(obj, "timestamp", book.timestamp))) return e;
    if ((e = get_optional_string(obj, "hash", book.hash))) return e;

    simdjson::ondemand::value bids_val;
    if ((e = find_field(obj, "bids", bids_val))) return e;
    if (!bids_val.is_null()) {
        simdjson::ondemand::array bids_arr;
        if ((e = bids_val.get_array().get(bids_arr))) return e;
        for (auto elem : bids_arr) {
            simdjson::ondemand::object lo; if ((e = elem.get_object().get(lo))) return e;
            OrderBookLevel l; get_string(lo, "price", l.price); get_string(lo, "size", l.size);
            book.bids.push_back(std::move(l));
        }
    }

    simdjson::ondemand::value asks_val;
    if ((e = find_field(obj, "asks", asks_val))) return e;
    if (!asks_val.is_null()) {
        simdjson::ondemand::array asks_arr;
        if ((e = asks_val.get_array().get(asks_arr))) return e;
        for (auto elem : asks_arr) {
            simdjson::ondemand::object lo; if ((e = elem.get_object().get(lo))) return e;
            OrderBookLevel l; get_string(lo, "price", l.price); get_string(lo, "size", l.size);
            book.asks.push_back(std::move(l));
        }
    }

    if ((e = get_string(obj, "min_order_size", book.min_order_size))) return e;
    if ((e = get_string(obj, "tick_size", book.tick_size))) return e;
    if ((e = get_bool(obj, "neg_risk", book.neg_risk))) return e;
    if ((e = get_optional_string(obj, "last_trade_price", book.last_trade_price))) return e;
    return simdjson::SUCCESS;
}

// ============================================================
// Main benchmark
// ============================================================

int main() {
    ankerl::nanobench::Bench bench;
    bench.title("Polymarket JSON Deserialization")
         .warmup(100)
         .minEpochIterations(5000)
         .relative(true);

    JsonParser parser;

    // Pre-pad all inputs for zero-copy parsing (simulates HttpClient buffer)
    auto pad = [](const std::string& s) {
        std::string r = s;
        r.reserve(s.size() + simdjson::SIMDJSON_PADDING);
        return r;
    };
    auto mid_p = pad(JSON_MIDPOINT);
    auto tick_p = pad(JSON_TICK_SIZE);
    auto neg_p = pad(JSON_NEG_RISK);
    auto book1_p = pad(JSON_ORDERBOOK_1);
    auto book10_p = pad(JSON_ORDERBOOK_10);
    auto gamma1_p = pad(JSON_GAMMA_MARKET);
    auto gamma10_p = pad(JSON_GAMMA_ARRAY_10);

    // --- CLOB pricing (On-Demand) ---
    bench.run("clob/midpoint", [&] {
        auto r = parse_json<MidpointResponse>(parser, mid_p, parse_midpoint);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    bench.run("clob/tick_size", [&] {
        auto r = parse_json<TickSizeResponse>(parser, tick_p, parse_tick);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    bench.run("clob/neg_risk", [&] {
        auto r = parse_json<NegRiskResponse>(parser, neg_p, parse_neg_risk);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    // --- CLOB orderbook (On-Demand) ---
    bench.run("clob/orderbook_1_level", [&] {
        auto r = parse_json<OrderBookSummary>(parser, book1_p, parse_book);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    bench.run("clob/orderbook_10_levels", [&] {
        auto r = parse_json<OrderBookSummary>(parser, book10_p, parse_book);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    // --- Gamma market (On-Demand — same fast parser as CLOB) ---

    bench.run("gamma/market_single", [&] {
        Arena arena(4096);
        auto r = parse_json<GammaMarket>(parser, gamma1_p,
            [&arena](simdjson::ondemand::document& doc, GammaMarket& m) {
                simdjson::ondemand::object obj;
                auto e = doc.get_object().get(obj);
                if (e) return e;
                return GammaClient::parse_market(obj, m, arena);
            });
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    bench.run("gamma/market_array_10", [&] {
        Arena arena(gamma10_p.size() * 2);
        auto doc = parser.parse(gamma10_p);
        std::vector<GammaMarket> result;
        result.reserve(10);
        simdjson::ondemand::array arr;
        doc.value_unsafe().get_array().get(arr);
        for (auto elem : arr) {
            simdjson::ondemand::object obj;
            elem.get_object().get(obj);
            result.emplace_back();
            GammaClient::parse_market(obj, result.back(), arena);
        }
        ankerl::nanobench::doNotOptimizeAway(result);
    });

    auto gamma100_p = pad(JSON_GAMMA_ARRAY_100);

    auto bench_array = [&](const char* name, std::string& json, int n) {
        bench.run(name, [&] {
            Arena arena(json.size());
            auto doc = parser.parse(json);
            std::vector<GammaMarket> result;
            result.reserve(n);
            simdjson::ondemand::array arr;
            doc.value_unsafe().get_array().get(arr);
            for (auto elem : arr) {
                simdjson::ondemand::object obj;
                elem.get_object().get(obj);
                result.emplace_back();
                GammaClient::parse_market(obj, result.back(), arena);
            }
            ankerl::nanobench::doNotOptimizeAway(result);
        });
    };

    bench_array("gamma/market_array_100", gamma100_p, 100);

    auto gamma200_p = pad(JSON_GAMMA_ARRAY_200);
    auto gamma500_p = pad(JSON_GAMMA_ARRAY_500);
    auto gamma1000_p = pad(JSON_GAMMA_ARRAY_1000);

    bench_array("gamma/market_array_200", gamma200_p, 200);
    bench_array("gamma/market_array_500", gamma500_p, 500);
    bench_array("gamma/market_array_1000", gamma1000_p, 1000);

    printf("\nInput sizes:\n");
    printf("  gamma_market:      %6zu bytes\n", JSON_GAMMA_MARKET.size());
    printf("  gamma_array_10:    %6zu bytes\n", JSON_GAMMA_ARRAY_10.size());
    printf("  gamma_array_100:   %6zu bytes\n", JSON_GAMMA_ARRAY_100.size());
    printf("  gamma_array_1000:  %6zu bytes\n", JSON_GAMMA_ARRAY_1000.size());
}
