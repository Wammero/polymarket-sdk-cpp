// Benchmark: simdjson+arena (production) vs Glaze for Gamma market parsing.

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <polymarket/core/arena.hpp>
#include <polymarket/gamma/gamma_client.hpp>
#include <polymarket/types/gamma.hpp>
#include <simdjson.h>
#include <glaze/glaze.hpp>

#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace polymarket;
using namespace polymarket::json;

// Glaze version of GammaMarket — std::string instead of string_view
struct GlzGammaMarket {
    std::optional<std::string> id, question, slug, description, image, icon, category;
    std::optional<std::string> outcomes, outcomePrices, clobTokenIds;
    bool active = false, closed = false, archived = false, acceptingOrders = false, negRisk = false;
    std::optional<bool> new_, featured, restricted, ready, funded, enableOrderBook;
    std::optional<bool> wideFormat, commentsEnabled, rfqEnabled, cyom;
    double volumeNum = 0, liquidityNum = 0;
    std::optional<double> volume24hr, volume1wk, volume1mo, volume1yr;
    std::optional<double> volumeClob, liquidityClob;
    double orderPriceMinTickSize = 0, orderMinSize = 0;
    std::optional<std::string> startDate, endDate, createdAt, updatedAt, closedTime;
    std::optional<std::string> conditionId, questionID;
    std::optional<double> spread, bestBid, bestAsk, lastTradePrice, competitive;
    std::optional<double> makerBaseFee, takerBaseFee;
    std::optional<std::string> resolvedBy, submitted_by, resolutionSource;
    std::optional<std::string> groupItemTitle, gameStartTime, gameId, sportsMarketType;
    std::optional<double> oneDayPriceChange, oneHourPriceChange, oneWeekPriceChange, oneMonthPriceChange;
    std::optional<double> rewardsMinSize, rewardsMaxSpread;
    std::optional<std::string> marketMakerAddress;

    // rename "new" → "new_" because "new" is keyword
    struct glaze {
        using T = GlzGammaMarket;
        static constexpr auto value = glz::object(
            "id", &T::id, "question", &T::question, "slug", &T::slug,
            "description", &T::description, "image", &T::image, "icon", &T::icon,
            "category", &T::category, "outcomes", &T::outcomes,
            "outcomePrices", &T::outcomePrices, "clobTokenIds", &T::clobTokenIds,
            "active", &T::active, "closed", &T::closed, "archived", &T::archived,
            "acceptingOrders", &T::acceptingOrders, "negRisk", &T::negRisk,
            "new", &T::new_, "featured", &T::featured, "restricted", &T::restricted,
            "ready", &T::ready, "funded", &T::funded, "enableOrderBook", &T::enableOrderBook,
            "volumeNum", &T::volumeNum, "liquidityNum", &T::liquidityNum,
            "volume24hr", &T::volume24hr, "volume1wk", &T::volume1wk,
            "volume1mo", &T::volume1mo, "volume1yr", &T::volume1yr,
            "orderPriceMinTickSize", &T::orderPriceMinTickSize,
            "orderMinSize", &T::orderMinSize,
            "startDate", &T::startDate, "endDate", &T::endDate,
            "createdAt", &T::createdAt, "updatedAt", &T::updatedAt,
            "conditionId", &T::conditionId, "questionID", &T::questionID,
            "spread", &T::spread, "bestBid", &T::bestBid, "bestAsk", &T::bestAsk,
            "lastTradePrice", &T::lastTradePrice, "competitive", &T::competitive,
            "makerBaseFee", &T::makerBaseFee, "takerBaseFee", &T::takerBaseFee,
            "resolvedBy", &T::resolvedBy, "submitted_by", &T::submitted_by,
            "resolutionSource", &T::resolutionSource,
            "groupItemTitle", &T::groupItemTitle,
            "gameStartTime", &T::gameStartTime, "gameId", &T::gameId,
            "sportsMarketType", &T::sportsMarketType,
            "oneDayPriceChange", &T::oneDayPriceChange,
            "oneHourPriceChange", &T::oneHourPriceChange,
            "oneWeekPriceChange", &T::oneWeekPriceChange,
            "oneMonthPriceChange", &T::oneMonthPriceChange,
            "rewardsMinSize", &T::rewardsMinSize, "rewardsMaxSpread", &T::rewardsMaxSpread,
            "marketMakerAddress", &T::marketMakerAddress,
            "volumeClob", &T::volumeClob, "liquidityClob", &T::liquidityClob,
            "wideFormat", &T::wideFormat, "commentsEnabled", &T::commentsEnabled,
            "rfqEnabled", &T::rfqEnabled, "cyom", &T::cyom,
            "closedTime", &T::closedTime
        );
    };
};

static const std::string JSON_MARKET = R"({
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
    "spread":null,"bestBid":null,"bestAsk":null,"lastTradePrice":null,
    "makerBaseFee":0,"takerBaseFee":0,"competitive":0.85,"rewardsMinSize":10,"rewardsMaxSpread":0.05,
    "volume1mo":50000,"volume1yr":200000,"liquidityClob":800,"volumeClob":150000,
    "oneDayPriceChange":0.02,"oneHourPriceChange":-0.01,"oneWeekPriceChange":0.05,"oneMonthPriceChange":0.1,
    "rfqEnabled":false,"cyom":false,"ready":true,"funded":true
})";

static std::string make_array(int n) {
    std::string s = "[";
    for (int i = 0; i < n; ++i) { if (i) s += ','; s += JSON_MARKET; }
    s += ']';
    return s;
}

int main() {
    auto json1 = JSON_MARKET;
    auto json10 = make_array(10);
    auto json100 = make_array(100);

    auto json1_p = json1; json1_p.reserve(json1_p.size() + simdjson::SIMDJSON_PADDING);
    auto json10_p = json10; json10_p.reserve(json10_p.size() + simdjson::SIMDJSON_PADDING);
    auto json100_p = json100; json100_p.reserve(json100_p.size() + simdjson::SIMDJSON_PADDING);

    JsonParser parser;

    ankerl::nanobench::Bench bench;
    bench.title("Gamma: simdjson+arena vs Glaze")
         .warmup(100)
         .minEpochIterations(5000)
         .relative(true);

    // === Single market ===
    bench.run("1/simdjson+arena", [&] {
        Arena arena(4096);
        auto doc = parser.parse(json1_p);
        simdjson::ondemand::object obj;
        doc.value_unsafe().get_object().get(obj);
        GammaMarket m{};
        GammaClient::parse_market(obj, m, arena);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    bench.run("1/glaze", [&] {
        GlzGammaMarket m{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(m, json1);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    // === 10 markets ===
    bench.run("10/simdjson+arena", [&] {
        Arena arena(json10_p.size());
        auto doc = parser.parse(json10_p);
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

    bench.run("10/glaze", [&] {
        std::vector<GlzGammaMarket> result;
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(result, json10);
        ankerl::nanobench::doNotOptimizeAway(result);
    });

    // === 100 markets ===
    bench.run("100/simdjson+arena", [&] {
        Arena arena(json100_p.size());
        auto doc = parser.parse(json100_p);
        std::vector<GammaMarket> result;
        result.reserve(100);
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

    bench.run("100/glaze", [&] {
        std::vector<GlzGammaMarket> result;
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(result, json100);
        ankerl::nanobench::doNotOptimizeAway(result);
    });

    printf("\nJSON sizes: 1=%zu  10=%zu  100=%zu\n", json1.size(), json10.size(), json100.size());
}
