#pragma once

#include <polymarket/core/small_vector.hpp>
#include <polymarket/types/aliases.hpp>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace polymarket {

// ============================================================
// Compact Gamma types — optimized for cache performance.
//
// No std::optional wrappers:
//   double: NaN = absent.  Check: std::isnan(field)
//   string_view: empty = absent.  Check: field.empty()
//   bool: packed into uint32_t bitfields.
//   int: -1 = absent.
//
// sizeof(GammaMarket): ~1328 bytes (was 1872 with optional).
// ============================================================

inline constexpr double NaN = __builtin_nan("");

struct GammaTag {
    int              id = 0;
    std::string_view label = "";
    std::string_view slug = "";
    bool             force_show = false;
    bool             force_hide = false;
    bool             is_carousel = false;
};

struct GammaMarket {
    // === Identifiers ===
    std::string_view id = "";
    std::string_view question = "";
    HexHash          condition_id;
    std::string_view slug = "";
    HexHash          question_id;

    // === Display ===
    std::string_view description = "";
    std::string_view image = "";
    std::string_view icon = "";
    std::string_view category = "";

    // === Outcomes ===
    std::string_view outcomes = "";
    std::string_view outcome_prices = "";
    std::string_view clob_token_ids = "";

    // === Bool flags (packed into bitfields) ===
    enum Flag : uint32_t {
        F_ACTIVE                = 1u << 0,
        F_CLOSED                = 1u << 1,
        F_ARCHIVED              = 1u << 2,
        F_ACCEPTING_ORDERS      = 1u << 3,
        F_NEG_RISK              = 1u << 4,
        F_NEW                   = 1u << 5,
        F_FEATURED              = 1u << 6,
        F_RESTRICTED            = 1u << 7,
        F_READY                 = 1u << 8,
        F_FUNDED                = 1u << 9,
        F_WIDE_FORMAT           = 1u << 10,
        F_COMMENTS_ENABLED      = 1u << 11,
        F_NOTIFICATIONS_ENABLED = 1u << 12,
        F_AUTO_ACTIVE           = 1u << 13,
        F_AUTO_RESOLVED         = 1u << 14,
        F_PENDING_DEPLOYMENT    = 1u << 15,
        F_DEPLOYING             = 1u << 16,
        F_FPMM_LIVE             = 1u << 17,
        F_MANUAL_ACTIVATION     = 1u << 18,
        F_CLEAR_BOOK_ON_START   = 1u << 19,
        F_NEG_RISK_OTHER        = 1u << 20,
        F_CYOM                  = 1u << 21,
        F_RFQ_ENABLED           = 1u << 22,
        F_ENABLE_ORDER_BOOK     = 1u << 23,
    };
    uint32_t flags = 0;
    uint32_t flags_set = 0;   // which flags were present in JSON

    bool active() const             { return flags & F_ACTIVE; }
    bool closed() const             { return flags & F_CLOSED; }
    bool archived() const           { return flags & F_ARCHIVED; }
    bool accepting_orders() const   { return flags & F_ACCEPTING_ORDERS; }
    bool neg_risk() const           { return flags & F_NEG_RISK; }
    bool enable_order_book() const  { return flags & F_ENABLE_ORDER_BOOK; }
    bool has_flag(Flag f) const     { return flags_set & f; }
    bool flag(Flag f) const         { return flags & f; }
    void set_flag(Flag f, bool val) {
        flags_set |= f;
        if (val) flags |= f; else flags &= ~f;
    }

    // === Volume / Liquidity (NaN = absent) ===
    double volume_num = 0;
    double liquidity_num = 0;
    double volume_24hr = NaN;
    double volume_1wk = NaN;
    double volume_1mo = NaN;
    double volume_1yr = NaN;
    double volume_clob = NaN;
    double volume_amm = NaN;
    double volume_24hr_clob = NaN;
    double volume_1wk_clob = NaN;
    double volume_1mo_clob = NaN;
    double volume_1yr_clob = NaN;
    double volume_24hr_amm = NaN;
    double volume_1wk_amm = NaN;
    double volume_1mo_amm = NaN;
    double volume_1yr_amm = NaN;
    double liquidity_clob = NaN;
    double liquidity_amm = NaN;

    // === Order book ===
    double order_price_min_tick_size = 0;
    double order_min_size = 0;

    // === Timestamps (empty = absent) ===
    std::string_view end_date = "";
    std::string_view start_date = "";
    std::string_view created_at = "";
    std::string_view updated_at = "";
    std::string_view closed_time = "";
    std::string_view game_start_time = "";
    std::string_view ready_timestamp = "";
    std::string_view funded_timestamp = "";
    std::string_view accepting_orders_timestamp = "";
    std::string_view deploying_timestamp = "";
    std::string_view event_start_time = "";

    // === UMA ===
    std::string_view uma_resolution_status = "";
    std::string_view uma_end_date = "";
    std::string_view uma_bond = "";
    double           uma_reward = NaN;

    // === Fees (NaN = absent) ===
    double maker_base_fee = NaN;
    double taker_base_fee = NaN;
    std::string_view fee = "";
    int    custom_liveness = -1;

    // === Sports ===
    std::string_view game_id = "";
    std::string_view sports_market_type = "";
    std::string_view line = "";
    int              seconds_delay = -1;
    std::string_view team_a_id = "";
    std::string_view team_b_id = "";

    // === Trading metrics (NaN = absent) ===
    double spread = NaN;
    double best_bid = NaN;
    double best_ask = NaN;
    double last_trade_price = NaN;
    double competitive = NaN;
    int    score = -1;

    // === Rewards ===
    double rewards_min_size = NaN;
    double rewards_max_spread = NaN;

    // === Resolution ===
    std::string_view resolved_by = "";
    std::string_view submitted_by = "";
    std::string_view resolution_source = "";

    // === Neg risk IDs ===
    HexHash neg_risk_market_id;
    HexHash neg_risk_request_id;

    // === Grouping ===
    std::string_view group_item_title = "";
    std::string_view group_item_threshold = "";
    std::string_view group_item_range = "";
    int              market_group = -1;
    int              curation_order = -1;

    // === Price changes (NaN = absent) ===
    double one_day_price_change = NaN;
    double one_hour_price_change = NaN;
    double one_week_price_change = NaN;
    double one_month_price_change = NaN;
    double one_year_price_change = NaN;

    // === Extra strings (empty = absent) ===
    std::string_view market_maker_address = "";
    std::string_view market_type = "";
    std::string_view format_type = "";
    std::string_view amm_type = "";
    std::string_view denomination_token = "";
    std::string_view creator = "";
    std::string_view past_slugs = "";
    std::string_view short_outcomes = "";

    // === Tags ===
    std::vector<GammaTag> tags;
};

struct GammaEvent {
    std::string_view id = "";
    std::string_view ticker = "";
    std::string_view slug = "";
    std::string_view title = "";
    std::string_view description = "";

    std::string_view start_date = "";
    std::string_view end_date = "";
    std::string_view created_at = "";
    std::string_view updated_at = "";

    std::string_view image = "";
    std::string_view icon = "";

    enum Flag : uint16_t {
        F_ACTIVE = 1, F_CLOSED = 2, F_ARCHIVED = 4,
        F_FEATURED = 8, F_RESTRICTED = 16, F_NEG_RISK = 32,
        F_CYOM = 64, F_ENABLE_ORDER_BOOK = 128,
        F_NEW = 256, F_COMMENTS_ENABLED = 512,
    };
    uint16_t flags = 0;
    uint16_t flags_set = 0;
    bool has_flag(Flag f) const { return flags_set & f; }
    bool flag(Flag f) const     { return flags & f; }
    void set_flag(Flag f, bool val) {
        flags_set |= f;
        if (val) flags |= f; else flags &= ~f;
    }

    double volume = 0;
    double liquidity = 0;
    double open_interest = NaN;
    double volume_24hr = NaN;
    double volume_1wk = NaN;
    double volume_1mo = NaN;
    double volume_1yr = NaN;
    double competitive = NaN;
    double liquidity_amm = NaN;
    double liquidity_clob = NaN;

    std::string_view category = "";
    std::string_view resolution_source = "";
    std::string_view closed_time = "";
    HexHash          neg_risk_market_id;
    int              neg_risk_fee_bips = -1;
    int              comment_count = -1;

    std::vector<GammaMarket>     markets;
    SmallVector<GammaTag, 4>     tags;
};

struct GammaSeries {
    std::string_view id = "";
    std::string_view ticker = "";
    std::string_view slug = "";
    std::string_view title = "";
    std::string_view subtitle = "";
    std::string_view description = "";
    std::string_view image = "";
    std::string_view icon = "";
    bool active = false;
    bool closed = false;
    bool archived = false;
    double volume = 0;
    double liquidity = 0;
};

struct GammaTeam {
    int              id = 0;
    std::string_view name = "";
    std::string_view league = "";
    std::string_view record = "";
    std::string_view logo = "";
    std::string_view abbreviation = "";
    std::string_view alias = "";
};

} // namespace polymarket
