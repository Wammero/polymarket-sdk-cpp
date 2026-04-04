#pragma once

#include <optional>
#include <string>
#include <vector>

namespace polymarket {

// Token within a CLOB market
struct ClobToken {
    std::string token_id;
    std::string outcome;
    double      price = 0;
    bool        winner = false;
};

// Reward rate info
struct RewardRate {
    std::string asset_address;
    double      rewards_daily_rate = 0;
};

// Rewards config for a market
struct Rewards {
    std::vector<RewardRate> rates;
    double min_size = 0;
    double max_spread = 0;
};

// GET /simplified-markets item
struct SimplifiedMarket {
    std::optional<std::string> condition_id;
    std::optional<std::vector<ClobToken>> tokens;
    bool active = false;
    bool closed = false;
    bool archived = false;
    bool accepting_orders = false;
};

// GET /markets (CLOB) full market response
struct ClobMarket {
    bool enable_order_book = false;
    bool active = false;
    bool closed = false;
    bool archived = false;
    bool accepting_orders = false;
    double minimum_order_size = 0;
    double minimum_tick_size = 0;
    std::optional<std::string> condition_id;
    std::optional<std::string> question_id;
    std::string question;
    std::string description;
    std::string market_slug;
    std::optional<std::string> end_date_iso;
    std::string icon;
    std::string image;
    bool neg_risk = false;
    std::optional<std::string> neg_risk_market_id;
    std::optional<std::string> neg_risk_request_id;
    double maker_base_fee = 0;
    double taker_base_fee = 0;
    bool notifications_enabled = false;
    int seconds_delay = 0;
    bool is_50_50_outcome = false;
    std::optional<std::string> accepting_order_timestamp;
    std::optional<std::string> game_start_time;
    std::optional<std::string> fpmm;
    std::optional<std::vector<ClobToken>> tokens;
    std::optional<std::vector<std::string>> tags;
};

// Price history point (GET /prices-history)
struct PricePoint {
    int64_t t = 0;
    double  p = 0;
};

// GET /prices-history response
struct PriceHistoryResponse {
    std::vector<PricePoint> history;
};

// GET /markets/live-activity/{condition_id}
struct LiveActivity {
    int id = 0;
    std::string condition_id;
    std::string question;
    std::string market_slug;
    std::string event_slug;
    std::string series_slug;
    std::string image;
    std::string icon;
    std::vector<std::string> tags;
};

} // namespace polymarket
