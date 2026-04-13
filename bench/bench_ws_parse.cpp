// Polymarket C++ SDK — WS JSON parsing benchmark: Glaze vs simdjson
//
// Compares hot-path message parsing (price_change, book) between
// Glaze (generic) and simdjson on-demand (zero-alloc parser).

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <polymarket/types/ws.hpp>
#include <polymarket/types/book.hpp>
#include <glaze/glaze.hpp>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#include <simdjson.h>
#pragma GCC diagnostic pop

#include <string>
#include <optional>

using namespace polymarket;

// ============================================================
// Realistic WS JSON fixtures (matches Polymarket format with spaces)
// ============================================================

// price_change — hot path, ~600 bytes, most frequent message
static const std::string JSON_PRICE_CHANGE = R"({
    "event_type": "price_change",
    "market": "0x52f880be80649009b84c378a5b0086f5a693345623da5eb057379a1525210b34",
    "timestamp": "1776088332220",
    "price_changes": [
        {"asset_id": "36707554860554904904448131166621986305359807993052974144232175276742605294461", "price": "0.85", "size": "1500", "side": "BUY", "hash": "abc123", "best_bid": "0.84", "best_ask": "0.85"},
        {"asset_id": "36707554860554904904448131166621986305359807993052974144232175276742605294461", "price": "0.86", "size": "0", "side": "SELL"}
    ]
})";

// book — initial dump element, ~2500 bytes with 10 levels
static const std::string JSON_BOOK = R"({
    "event_type": "book",
    "asset_id": "110496565294597456703645002727316823537721809750195998104057118938815092320512",
    "market": "0x52f880be80649009b84c378a5b0086f5a693345623da5eb057379a1525210b34",
    "timestamp": "1776088332220",
    "bids": [
        {"price": "0.15", "size": "822"},
        {"price": "0.14", "size": "2127"},
        {"price": "0.13", "size": "5"},
        {"price": "0.12", "size": "1500"},
        {"price": "0.11", "size": "3000"}
    ],
    "asks": [
        {"price": "0.16", "size": "3"},
        {"price": "0.17", "size": "3651"},
        {"price": "0.18", "size": "525"},
        {"price": "0.19", "size": "800"},
        {"price": "0.20", "size": "1200"}
    ],
    "hash": "0xdeadbeef"
})";

// last_trade_price — trade execution, ~400 bytes
static const std::string JSON_TRADE = R"({
    "event_type": "last_trade_price",
    "asset_id": "36707554860554904904448131166621986305359807993052974144232175276742605294461",
    "market": "0x52f880be80649009b84c378a5b0086f5a693345623da5eb057379a1525210b34",
    "price": "0.85",
    "side": "BUY",
    "size": "500",
    "timestamp": "1776088332220"
})";

// ============================================================
// simdjson parsers (same as in ws_client.cpp)
// ============================================================

static std::string sj_str(simdjson::simdjson_result<simdjson::ondemand::value> v) {
    auto sv = v.get_string();
    return sv.error() ? std::string{} : std::string(sv.value());
}

static std::optional<std::string> sj_opt(simdjson::simdjson_result<simdjson::ondemand::value> v) {
    auto sv = v.get_string();
    return sv.error() ? std::nullopt : std::optional{std::string(sv.value())};
}

static bool parse_price_change_sj(simdjson::ondemand::value obj, WsPriceChange& out) {
    out.event_type = sj_str(obj["event_type"]);
    out.market     = sj_str(obj["market"]);
    out.timestamp  = sj_str(obj["timestamp"]);
    out.price_changes.clear();
    auto pcs = obj["price_changes"];
    if (pcs.error()) return false;
    for (auto pc : pcs.get_array()) {
        auto o = pc.get_object();
        WsPriceChangeBatch batch;
        batch.asset_id = sj_str(o["asset_id"]);
        batch.price    = sj_str(o["price"]);
        batch.size     = sj_str(o["size"]);
        batch.side     = sj_str(o["side"]);
        batch.hash     = sj_opt(o["hash"]);
        batch.best_bid = sj_opt(o["best_bid"]);
        batch.best_ask = sj_opt(o["best_ask"]);
        out.price_changes.push_back(std::move(batch));
    }
    return true;
}

static bool parse_book_sj(simdjson::ondemand::value obj, WsBookUpdate& out) {
    out.event_type = sj_str(obj["event_type"]);
    out.asset_id   = sj_str(obj["asset_id"]);
    out.market     = sj_str(obj["market"]);
    out.timestamp  = sj_str(obj["timestamp"]);
    out.bids.clear();
    auto bids = obj["bids"];
    if (!bids.error()) {
        for (auto b : bids.get_array()) {
            auto o = b.get_object();
            OrderBookLevel lvl;
            lvl.price = sj_str(o["price"]);
            lvl.size  = sj_str(o["size"]);
            out.bids.push_back(std::move(lvl));
        }
    }
    out.asks.clear();
    auto asks = obj["asks"];
    if (!asks.error()) {
        for (auto a : asks.get_array()) {
            auto o = a.get_object();
            OrderBookLevel lvl;
            lvl.price = sj_str(o["price"]);
            lvl.size  = sj_str(o["size"]);
            out.asks.push_back(std::move(lvl));
        }
    }
    out.hash = sj_str(obj["hash"]);
    return true;
}

static bool parse_trade_sj(simdjson::ondemand::value obj, WsLastTradePrice& out) {
    out.event_type = sj_str(obj["event_type"]);
    out.asset_id   = sj_str(obj["asset_id"]);
    out.market     = sj_str(obj["market"]);
    out.price      = sj_str(obj["price"]);
    out.side       = sj_opt(obj["side"]);
    out.size       = sj_opt(obj["size"]);
    out.timestamp  = sj_str(obj["timestamp"]);
    return true;
}

// ============================================================
// Benchmarks
// ============================================================

static constexpr auto glaze_opts = glz::opts{.error_on_unknown_keys = false};

int main() {
    ankerl::nanobench::Bench bench;
    bench.warmup(1000).minEpochIterations(5000);

    // --- price_change ---

    bench.run("price_change: Glaze", [&] {
        std::string buf = JSON_PRICE_CHANGE;
        WsPriceChange m;
        glz::read<glaze_opts>(m, buf);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    simdjson::ondemand::parser sj_parser;
    simdjson::padded_string sj_pc(JSON_PRICE_CHANGE.size() + simdjson::SIMDJSON_PADDING);

    bench.run("price_change: simdjson", [&] {
        std::memcpy(sj_pc.data(), JSON_PRICE_CHANGE.data(), JSON_PRICE_CHANGE.size());
        auto doc = sj_parser.iterate(sj_pc.data(), JSON_PRICE_CHANGE.size(),
                                     JSON_PRICE_CHANGE.size() + simdjson::SIMDJSON_PADDING);
        WsPriceChange m;
        parse_price_change_sj(doc.value(), m);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    // --- book ---

    bench.run("book: Glaze", [&] {
        std::string buf = JSON_BOOK;
        WsBookUpdate m;
        glz::read<glaze_opts>(m, buf);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    simdjson::padded_string sj_book(JSON_BOOK.size() + simdjson::SIMDJSON_PADDING);

    bench.run("book: simdjson", [&] {
        std::memcpy(sj_book.data(), JSON_BOOK.data(), JSON_BOOK.size());
        auto doc = sj_parser.iterate(sj_book.data(), JSON_BOOK.size(),
                                     JSON_BOOK.size() + simdjson::SIMDJSON_PADDING);
        WsBookUpdate m;
        parse_book_sj(doc.value(), m);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    // --- last_trade_price ---

    bench.run("trade: Glaze", [&] {
        std::string buf = JSON_TRADE;
        WsLastTradePrice m;
        glz::read<glaze_opts>(m, buf);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    simdjson::padded_string sj_trade(JSON_TRADE.size() + simdjson::SIMDJSON_PADDING);

    bench.run("trade: simdjson", [&] {
        std::memcpy(sj_trade.data(), JSON_TRADE.data(), JSON_TRADE.size());
        auto doc = sj_parser.iterate(sj_trade.data(), JSON_TRADE.size(),
                                     JSON_TRADE.size() + simdjson::SIMDJSON_PADDING);
        WsLastTradePrice m;
        parse_trade_sj(doc.value(), m);
        ankerl::nanobench::doNotOptimizeAway(m);
    });
}
