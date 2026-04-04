// Benchmark: Glaze parsing for CLOB response types.

#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include <polymarket/types/market.hpp>
#include <polymarket/types/book.hpp>
#include <polymarket/types/api.hpp>

#include <glaze/glaze.hpp>

#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace polymarket;

static std::string read_file(const char* path) {
    std::ifstream f(path);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// Glaze struct — same fields as ClobMarket but with glz metadata
struct GlzToken {
    std::string token_id;
    std::string outcome;
    double price = 0;
    bool winner = false;
};

struct GlzMarket {
    bool enable_order_book = false;
    bool active = false;
    bool closed = false;
    bool archived = false;
    bool accepting_orders = false;
    double minimum_order_size = 0;
    double minimum_tick_size = 0;
    std::optional<std::string> condition_id;
    std::optional<std::string> question_id;
    std::optional<std::string> question;
    std::optional<std::string> description;
    std::optional<std::string> market_slug;
    std::optional<std::string> end_date_iso;
    std::optional<std::string> icon;
    std::optional<std::string> image;
    bool neg_risk = false;
    double maker_base_fee = 0;
    double taker_base_fee = 0;
    bool notifications_enabled = false;
    bool is_50_50_outcome = false;
    std::optional<std::string> neg_risk_market_id;
    std::optional<std::string> neg_risk_request_id;
    std::optional<std::string> accepting_order_timestamp;
    std::optional<std::string> game_start_time;
    std::optional<std::string> fpmm;
    int seconds_delay = 0;
    std::optional<std::vector<GlzToken>> tokens;
    std::optional<std::vector<std::string>> tags;
};

struct GlzPage {
    std::vector<GlzMarket> data;
    std::string next_cursor;
    uint64_t limit = 0;
    uint64_t count = 0;
};

// Glaze orderbook types
struct GlzOrderLevel {
    std::string price;
    std::string size;
};

struct GlzBook {
    std::string market;
    std::string asset_id;
    std::string timestamp;
    std::optional<std::string> hash;
    std::vector<GlzOrderLevel> bids;
    std::vector<GlzOrderLevel> asks;
    std::string min_order_size;
    std::string tick_size;
    bool neg_risk = false;
    std::optional<std::string> last_trade_price;
};

struct GlzPricePoint {
    int64_t t = 0;
    double p = 0;
};

struct GlzPriceHistory {
    std::vector<GlzPricePoint> history;
};

int main() {
    auto book_json = read_file("bench/fixtures/book.json");
    auto history_json = read_file("bench/fixtures/price_history.json");
    auto markets_json = read_file("bench/fixtures/clob_markets.json");

    if (markets_json.empty()) {
        printf("ERROR: Run from project root. Fixtures not found.\n");
        return 1;
    }

    ankerl::nanobench::Bench bench;
    bench.title("Glaze Parsing Benchmarks")
         .warmup(50)
         .minEpochIterations(100)
         .relative(true);

    // === Book (Glaze) ===
    bench.run("book/glaze", [&] {
        GlzBook b{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(b, book_json);
        ankerl::nanobench::doNotOptimizeAway(b);
        ankerl::nanobench::doNotOptimizeAway(ec);
    });

    // === Price history (Glaze) ===
    bench.run("history/glaze", [&] {
        GlzPriceHistory h{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(h, history_json);
        ankerl::nanobench::doNotOptimizeAway(h);
        ankerl::nanobench::doNotOptimizeAway(ec);
    });

    // === Markets page (Glaze) ===
    bench.run("markets/glaze", [&] {
        GlzPage page{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(page, markets_json);
        ankerl::nanobench::doNotOptimizeAway(page);
        ankerl::nanobench::doNotOptimizeAway(ec);
    });

    printf("\nFixture sizes:\n");
    printf("  book:          %8zu bytes\n", book_json.size());
    printf("  price_history: %8zu bytes\n", history_json.size());
    printf("  markets_page:  %8zu bytes\n", markets_json.size());
}
