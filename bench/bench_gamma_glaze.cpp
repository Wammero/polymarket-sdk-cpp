// Gamma parsing benchmark: Glaze (production) vs Rust SDK comparison.

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>
#include <polymarket/types/gamma.hpp>
#include <glaze/glaze.hpp>
#include <string>
#include <vector>

using namespace polymarket;

static const std::string JSON_MARKET = R"({"id":"1237864","question":"Counter-Strike: Acend vs Bebop","conditionId":"0xa6d544024ed0b1de9e0cd6c0327a7c18a872e5875f40ceafb61937bccd43f248","slug":"cs2-ace1-bbp","resolutionSource":"https://sofascore.com","endDate":"2026-01-23T18:30:00Z","startDate":"2026-01-22T00:01:27Z","image":"https://img.png","icon":"https://icon.png","description":"Match description","outcomes":"[\"Acend\",\"Bebop\"]","outcomePrices":"[\"1\",\"0\"]","active":true,"closed":true,"createdAt":"2026-01-22T00:00:11Z","updatedAt":"2026-01-25T00:21:37Z","new":false,"featured":false,"submitted_by":"0x91430CaD2d3975766499717fA0D66A78D814E5c5","archived":false,"resolvedBy":"0x65070BE91477460D8A7AeEb94ef92fe056C2f2A7","restricted":true,"groupItemTitle":"Match Winner","questionID":"0x432ea6aab86e58e5413a12dc5b66a40cd5dfc82d85aec8ea006016008c565ded","enableOrderBook":true,"orderPriceMinTickSize":0.001,"orderMinSize":5,"volumeNum":9999.995,"liquidityNum":1101.96,"volume24hr":9999.99,"volume1wk":9999.99,"clobTokenIds":"[\"139153\",\"527916\"]","acceptingOrders":false,"negRisk":false,"spread":null,"bestBid":null,"bestAsk":null,"lastTradePrice":null,"makerBaseFee":0,"takerBaseFee":0,"competitive":0.85,"rewardsMinSize":10,"rewardsMaxSpread":0.05,"volume1mo":50000,"volume1yr":200000,"liquidityClob":800,"volumeClob":150000,"oneDayPriceChange":0.02,"oneHourPriceChange":-0.01,"oneWeekPriceChange":0.05,"oneMonthPriceChange":0.1,"rfqEnabled":false,"cyom":false,"ready":true,"funded":true})";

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
    auto json1000 = make_array(1000);

    ankerl::nanobench::Bench bench;
    bench.title("Gamma Parsing (Glaze)")
         .warmup(100)
         .minEpochIterations(5000)
         .relative(true);

    bench.run("1_market", [&] {
        GammaMarket m{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false, .minified = true}>(m, json1);
        ankerl::nanobench::doNotOptimizeAway(m);
    });

    bench.run("10_markets", [&] {
        std::vector<GammaMarket> v;
        (void)glz::read<glz::opts{.error_on_unknown_keys = false, .minified = true}>(v, json10);
        ankerl::nanobench::doNotOptimizeAway(v);
    });

    bench.run("100_markets", [&] {
        std::vector<GammaMarket> v;
        (void)glz::read<glz::opts{.error_on_unknown_keys = false, .minified = true}>(v, json100);
        ankerl::nanobench::doNotOptimizeAway(v);
    });

    bench.run("1000_markets", [&] {
        std::vector<GammaMarket> v;
        (void)glz::read<glz::opts{.error_on_unknown_keys = false, .minified = true}>(v, json1000);
        ankerl::nanobench::doNotOptimizeAway(v);
    });

    printf("\nJSON sizes: 1=%zu 10=%zu 100=%zu 1000=%zu\n",
           json1.size(), json10.size(), json100.size(), json1000.size());
}
