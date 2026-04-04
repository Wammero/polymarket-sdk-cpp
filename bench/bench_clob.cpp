// CLOB API parsing benchmarks — C++ (Glaze) vs comparison data from Rust (serde_json).
// Uses real API response fixtures.

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <polymarket/types/api.hpp>
#include <polymarket/types/book.hpp>
#include <polymarket/types/market.hpp>
#include <polymarket/types/enums.hpp>
#include <glaze/glaze.hpp>
#include <fstream>
#include <string>

using namespace polymarket;

static std::string read_file(const char* path) {
    std::ifstream f(path);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

int main() {
    auto midpoint_json = read_file("bench/fixtures/midpoint.json");
    auto book_json = read_file("bench/fixtures/book.json");
    auto history_json = read_file("bench/fixtures/price_history.json");
    auto markets_json = read_file("bench/fixtures/clob_markets.json");

    if (midpoint_json.empty() || book_json.empty()) {
        printf("ERROR: Run from project root. Fixtures not found in bench/fixtures/\n");
        return 1;
    }

    ankerl::nanobench::Bench bench;
    bench.title("CLOB API Parsing (Glaze)")
         .warmup(100)
         .minEpochIterations(5000)
         .relative(true);

    // --- Midpoint (16 bytes) ---
    bench.run("midpoint", [&] {
        MidpointResponse r{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(r, midpoint_json);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    // --- Orderbook ---
    bench.run("book", [&] {
        OrderBookSummary r{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(r, book_json);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    // --- Price history ---
    bench.run("price_history", [&] {
        PriceHistoryResponse r{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(r, history_json);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    // --- Markets page (1.8MB) ---
    bench.run("markets_page", [&] {
        Page<ClobMarket> r{};
        (void)glz::read<glz::opts{.error_on_unknown_keys = false}>(r, markets_json);
        ankerl::nanobench::doNotOptimizeAway(r);
    });

    printf("\nFixture sizes:\n");
    printf("  midpoint:      %8zu bytes\n", midpoint_json.size());
    printf("  book:          %8zu bytes\n", book_json.size());
    printf("  price_history: %8zu bytes\n", history_json.size());
    printf("  markets_page:  %8zu bytes\n", markets_json.size());
}
