#pragma once

// Gamma API client — public market data (markets, events, tags, series, teams).
// Uses simdjson on-demand parser + arena allocator for zero-copy string_view fields.
// ArenaResult<T> bundles parsed data + arena lifetime for safe ownership.

#include <polymarket/config.hpp>
#include <polymarket/core/arena.hpp>
#include <polymarket/error.hpp>
#include <polymarket/http_client.hpp>
#include <polymarket/json/parse.hpp>
#include <polymarket/gamma/gamma_types.hpp>
#include <polymarket/types/gamma.hpp>
#include <ankerl/unordered_dense.h>
#include <simdjson.h>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace polymarket {

// ============================================================
// ParseFn: signature for arena-backed single-pass parsers.
// ============================================================
template<typename T>
using ParseFn = simdjson::error_code (*)(simdjson::ondemand::object&, T&, Arena&);

class GammaClient {
public:
    explicit GammaClient(std::string host = std::string(GAMMA_API_URL))
        : http_(std::move(host)) {}

    // ============================================================
    // Markets
    // ============================================================

    // Simple passthrough — no client-side tag filtering.
    Result<ArenaResult<std::vector<GammaMarket>>> get_markets(const MarketsFilter& filter = {}) {
        return get_array<GammaMarket>("markets", filter.to_query_params(), parse_market);
    }

    Result<ArenaResult<GammaMarket>> get_market(const std::string& id) {
        return get_one<GammaMarket>("markets/" + id, {}, parse_market);
    }

    Result<ArenaResult<GammaMarket>> get_market_by_slug(const std::string& slug) {
        return get_one<GammaMarket>("markets/slug/" + slug, {}, parse_market);
    }

    // Batch: fetch multiple markets by slugs in one API call.
    // API: GET /markets?slug=X&slug=Y&slug=Z
    Result<ArenaResult<std::vector<GammaMarket>>> get_markets_by_slugs(
            std::initializer_list<std::string_view> slugs) {
        MarketsFilter f;
        f.limit = static_cast<int>(slugs.size());
        for (auto sv : slugs) f.slug.emplace_back(sv);
        return get_markets(f);
    }

    Result<ArenaResult<std::vector<GammaMarket>>> get_markets_by_slugs(
            const std::vector<std::string>& slugs) {
        MarketsFilter f;
        f.limit = static_cast<int>(slugs.size());
        f.slug = slugs;
        return get_markets(f);
    }

    Result<ArenaResult<std::vector<GammaTag>>> get_market_tags(const std::string& id) {
        return get_array<GammaTag>("markets/" + id + "/tags", {}, parse_tag);
    }

    // ============================================================
    // Events
    // ============================================================

    // Simple passthrough — no client-side tag filtering.
    Result<ArenaResult<std::vector<GammaEvent>>> get_events(const EventsFilter& filter = {}) {
        return get_array<GammaEvent>("events", filter.to_query_params(), parse_event);
    }

    Result<ArenaResult<GammaEvent>> get_event(const std::string& id) {
        return get_one<GammaEvent>("events/" + id, {}, parse_event);
    }

    Result<ArenaResult<GammaEvent>> get_event_by_slug(const std::string& slug) {
        return get_one<GammaEvent>("events/slug/" + slug, {}, parse_event);
    }

    // Batch: fetch multiple events by slugs in one API call.
    Result<ArenaResult<std::vector<GammaEvent>>> get_events_by_slugs(
            std::initializer_list<std::string_view> slugs) {
        EventsFilter f;
        f.limit = static_cast<int>(slugs.size());
        for (auto sv : slugs) f.slug.emplace_back(sv);
        return get_events(f);
    }

    Result<ArenaResult<std::vector<GammaEvent>>> get_events_by_slugs(
            const std::vector<std::string>& slugs) {
        EventsFilter f;
        f.limit = static_cast<int>(slugs.size());
        f.slug = slugs;
        return get_events(f);
    }

    Result<ArenaResult<std::vector<GammaTag>>> get_event_tags(const std::string& id) {
        return get_array<GammaTag>("events/" + id + "/tags", {}, parse_tag);
    }

    // ============================================================
    // Tags
    // ============================================================

    Result<ArenaResult<std::vector<GammaTag>>> get_tags(const TagsFilter& filter = {}) {
        return get_array<GammaTag>("tags", filter.to_query_params(), parse_tag);
    }

    Result<ArenaResult<GammaTag>> get_tag(int id) {
        return get_one<GammaTag>("tags/" + std::to_string(id), {}, parse_tag);
    }

    Result<ArenaResult<GammaTag>> get_tag_by_slug(const std::string& slug) {
        return get_one<GammaTag>("tags/slug/" + slug, {}, parse_tag);
    }

    Result<std::string> get_related_tags_by_id(const std::string& id) {
        return http_.get("tags/" + id + "/related-tags");
    }

    Result<std::string> get_related_tags_by_slug(const std::string& slug) {
        return http_.get("tags/slug/" + slug + "/related-tags");
    }

    // ============================================================
    // Series
    // ============================================================

    Result<ArenaResult<std::vector<GammaSeries>>> get_series() {
        return get_array<GammaSeries>("series", {}, parse_series);
    }

    Result<ArenaResult<GammaSeries>> get_series_by_id(const std::string& id) {
        return get_one<GammaSeries>("series/" + id, {}, parse_series);
    }

    // ============================================================
    // Teams / Sports
    // ============================================================

    Result<ArenaResult<std::vector<GammaTeam>>> get_teams() {
        return get_array<GammaTeam>("teams", {}, parse_team);
    }

    Result<std::string> get_sports() { return http_.get("sports"); }
    Result<std::string> get_sports_market_types() { return http_.get("sports/market-types"); }

    // ============================================================
    // Profiles / Comments / Search / Status
    // ============================================================

    Result<std::string> get_status() { return http_.get("status"); }

    Result<std::string> get_public_profile(const std::string& address) {
        QueryParams p; p.add("address", address);
        return http_.get("public-profile", {}, p);
    }

    Result<std::string> get_comments(const std::string& parent_entity_type,
                                      const std::string& parent_entity_id,
                                      std::optional<int> limit = std::nullopt) {
        QueryParams p;
        p.add("parent_entity_type", parent_entity_type);
        p.add("parent_entity_id", parent_entity_id);
        p.add_opt("limit", limit);
        return http_.get("comments", {}, p);
    }

    Result<std::string> search(const SearchFilter& filter) {
        return http_.get("public-search", {}, filter.to_query_params());
    }

    // ============================================================
    // Auto-pagination
    // ============================================================

    Result<ArenaResult<std::vector<GammaMarket>>> get_all_markets(MarketsFilter filter,
                                                                   int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return paginate<GammaMarket>([&](int l, int o) {
            filter.limit = l; filter.offset = o; return get_markets(filter);
        }, limit, delay_ms, max_pages);
    }

    Result<ArenaResult<std::vector<GammaEvent>>> get_all_events(EventsFilter filter,
                                                                  int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return paginate<GammaEvent>([&](int l, int o) {
            filter.limit = l; filter.offset = o; return get_events(filter);
        }, limit, delay_ms, max_pages);
    }

    // ============================================================
    // Streaming: process each element without storing all in memory.
    // ============================================================

    template<typename Fn>
    Result<void> for_each_market(MarketsFilter filter, Fn&& fn,
                                  int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return for_each_impl<GammaMarket>([&](int l, int o) {
            filter.limit = l; filter.offset = o;
            return get_array<GammaMarket>("markets", filter.to_query_params(), parse_market);
        }, std::forward<Fn>(fn), limit, delay_ms, max_pages);
    }

    template<typename Fn>
    Result<void> for_each_event(EventsFilter filter, Fn&& fn,
                                 int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return for_each_impl<GammaEvent>([&](int l, int o) {
            filter.limit = l; filter.offset = o;
            return get_array<GammaEvent>("events", filter.to_query_params(), parse_event);
        }, std::forward<Fn>(fn), limit, delay_ms, max_pages);
    }

    // ============================================================
    // Filtered fetch: get only elements matching a predicate.
    // Returns ArenaResult — string_views stay valid.
    //
    // Usage:
    //   auto result = gamma.get_markets_where(filter, [](const GammaMarket& m) {
    //       return !m.tags.empty() && m.tags[0].label[0] == 'S';
    //   });
    //   for (auto& m : result->data) use(m.question); // alive
    // ============================================================

    template<typename Pred>
    Result<ArenaResult<std::vector<GammaMarket>>> get_markets_where(
            MarketsFilter filter, Pred&& pred,
            int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return filter_paginate<GammaMarket>([&](int l, int o) {
            filter.limit = l; filter.offset = o;
            return get_array<GammaMarket>("markets", filter.to_query_params(), parse_market);
        }, std::forward<Pred>(pred), limit, delay_ms, max_pages);
    }

    template<typename Pred>
    Result<ArenaResult<std::vector<GammaEvent>>> get_events_where(
            EventsFilter filter, Pred&& pred,
            int limit = 100, int delay_ms = 0, int max_pages = 0) {
        return filter_paginate<GammaEvent>([&](int l, int o) {
            filter.limit = l; filter.offset = o;
            return get_array<GammaEvent>("events", filter.to_query_params(), parse_event);
        }, std::forward<Pred>(pred), limit, delay_ms, max_pages);
    }

    // ============================================================
    // Public parsers (for benchmarks / external use)
    // ============================================================

    // --- Hashmap dispatch for parse_market ---

    // Market field enum — one per JSON key we care about.
    enum class MF : uint8_t {
        // Identifiers
        ID, QUESTION, CONDITION_ID, SLUG, QUESTION_ID,
        // Display
        DESCRIPTION, IMAGE, ICON, CATEGORY,
        // Outcomes
        OUTCOMES, OUTCOME_PRICES, CLOB_TOKEN_IDS,
        // Bools
        ACTIVE, CLOSED, ARCHIVED, ACCEPTING_ORDERS, NEG_RISK,
        NEW_MARKET, FEATURED, RESTRICTED, READY, FUNDED,
        WIDE_FORMAT, COMMENTS_ENABLED, NOTIFICATIONS_ENABLED,
        AUTO_ACTIVE, AUTO_RESOLVED, PENDING_DEPLOYMENT, DEPLOYING,
        FPMM_LIVE, MANUAL_ACTIVATION, CLEAR_BOOK_ON_START,
        NEG_RISK_OTHER, CYOM, RFQ_ENABLED, ENABLE_ORDER_BOOK,
        // Volume / Liquidity
        VOLUME_NUM, LIQUIDITY_NUM,
        VOLUME_24HR, VOLUME_1WK, VOLUME_1MO, VOLUME_1YR,
        VOLUME_CLOB, VOLUME_AMM,
        VOLUME_24HR_CLOB, VOLUME_1WK_CLOB, VOLUME_1MO_CLOB, VOLUME_1YR_CLOB,
        VOLUME_24HR_AMM, VOLUME_1WK_AMM, VOLUME_1MO_AMM, VOLUME_1YR_AMM,
        LIQUIDITY_CLOB, LIQUIDITY_AMM,
        // Order book
        ORDER_PRICE_MIN_TICK_SIZE, ORDER_MIN_SIZE,
        // Timestamps
        END_DATE, START_DATE, CREATED_AT, UPDATED_AT, CLOSED_TIME,
        GAME_START_TIME, READY_TIMESTAMP, FUNDED_TIMESTAMP,
        ACCEPTING_ORDERS_TIMESTAMP, DEPLOYING_TIMESTAMP, EVENT_START_TIME,
        // UMA
        UMA_RESOLUTION_STATUS, UMA_END_DATE, UMA_BOND, UMA_REWARD,
        // Fees
        MAKER_BASE_FEE, TAKER_BASE_FEE, FEE, CUSTOM_LIVENESS,
        // Sports
        GAME_ID, SPORTS_MARKET_TYPE, LINE, SECONDS_DELAY,
        TEAM_A_ID, TEAM_B_ID,
        // Trading metrics
        SPREAD, BEST_BID, BEST_ASK, LAST_TRADE_PRICE, COMPETITIVE, SCORE,
        // Rewards
        REWARDS_MIN_SIZE, REWARDS_MAX_SPREAD,
        // Resolution
        RESOLVED_BY, SUBMITTED_BY, RESOLUTION_SOURCE,
        // Neg risk IDs
        NEG_RISK_MARKET_ID, NEG_RISK_REQUEST_ID,
        // Grouping
        GROUP_ITEM_TITLE, GROUP_ITEM_THRESHOLD, GROUP_ITEM_RANGE,
        MARKET_GROUP, CURATION_ORDER,
        // Price changes
        ONE_DAY_PRICE_CHANGE, ONE_HOUR_PRICE_CHANGE,
        ONE_WEEK_PRICE_CHANGE, ONE_MONTH_PRICE_CHANGE, ONE_YEAR_PRICE_CHANGE,
        // Extra strings
        MARKET_MAKER_ADDRESS, MARKET_TYPE, FORMAT_TYPE, AMM_TYPE,
        DENOMINATION_TOKEN, CREATOR, PAST_SLUGS, SHORT_OUTCOMES,
        // Tags (nested array)
        TAGS,
    };

    // Build the static hashmap from JSON key -> MF enum.
    static const ankerl::unordered_dense::map<std::string_view, MF>& market_field_map() {
        static const ankerl::unordered_dense::map<std::string_view, MF> map = {
            // Identifiers
            {"id", MF::ID}, {"question", MF::QUESTION},
            {"conditionId", MF::CONDITION_ID}, {"slug", MF::SLUG},
            {"questionID", MF::QUESTION_ID},
            // Display
            {"description", MF::DESCRIPTION}, {"image", MF::IMAGE},
            {"icon", MF::ICON}, {"category", MF::CATEGORY},
            // Outcomes
            {"outcomes", MF::OUTCOMES}, {"outcomePrices", MF::OUTCOME_PRICES},
            {"clobTokenIds", MF::CLOB_TOKEN_IDS},
            // Bools
            {"active", MF::ACTIVE}, {"closed", MF::CLOSED},
            {"archived", MF::ARCHIVED}, {"acceptingOrders", MF::ACCEPTING_ORDERS},
            {"negRisk", MF::NEG_RISK}, {"new", MF::NEW_MARKET},
            {"featured", MF::FEATURED}, {"restricted", MF::RESTRICTED},
            {"ready", MF::READY}, {"funded", MF::FUNDED},
            {"wideFormat", MF::WIDE_FORMAT}, {"commentsEnabled", MF::COMMENTS_ENABLED},
            {"notificationsEnabled", MF::NOTIFICATIONS_ENABLED},
            {"automaticallyActive", MF::AUTO_ACTIVE}, {"automaticallyResolved", MF::AUTO_RESOLVED},
            {"pendingDeployment", MF::PENDING_DEPLOYMENT}, {"deploying", MF::DEPLOYING},
            {"fpmmLive", MF::FPMM_LIVE}, {"manualActivation", MF::MANUAL_ACTIVATION},
            {"clearBookOnStart", MF::CLEAR_BOOK_ON_START},
            {"negRiskOther", MF::NEG_RISK_OTHER}, {"cyom", MF::CYOM},
            {"rfqEnabled", MF::RFQ_ENABLED}, {"enableOrderBook", MF::ENABLE_ORDER_BOOK},
            // Volume / Liquidity
            {"volumeNum", MF::VOLUME_NUM}, {"liquidityNum", MF::LIQUIDITY_NUM},
            {"volume24hr", MF::VOLUME_24HR}, {"volume1wk", MF::VOLUME_1WK},
            {"volume1mo", MF::VOLUME_1MO}, {"volume1yr", MF::VOLUME_1YR},
            {"volumeClob", MF::VOLUME_CLOB}, {"volumeAmm", MF::VOLUME_AMM},
            {"volume24hrClob", MF::VOLUME_24HR_CLOB}, {"volume1wkClob", MF::VOLUME_1WK_CLOB},
            {"volume1moClob", MF::VOLUME_1MO_CLOB}, {"volume1yrClob", MF::VOLUME_1YR_CLOB},
            {"volume24hrAmm", MF::VOLUME_24HR_AMM}, {"volume1wkAmm", MF::VOLUME_1WK_AMM},
            {"volume1moAmm", MF::VOLUME_1MO_AMM}, {"volume1yrAmm", MF::VOLUME_1YR_AMM},
            {"liquidityClob", MF::LIQUIDITY_CLOB}, {"liquidityAmm", MF::LIQUIDITY_AMM},
            // Order book
            {"orderPriceMinTickSize", MF::ORDER_PRICE_MIN_TICK_SIZE},
            {"orderMinSize", MF::ORDER_MIN_SIZE},
            // Timestamps
            {"endDate", MF::END_DATE}, {"startDate", MF::START_DATE},
            {"createdAt", MF::CREATED_AT}, {"updatedAt", MF::UPDATED_AT},
            {"closedTime", MF::CLOSED_TIME}, {"gameStartTime", MF::GAME_START_TIME},
            {"readyTimestamp", MF::READY_TIMESTAMP}, {"fundedTimestamp", MF::FUNDED_TIMESTAMP},
            {"acceptingOrdersTimestamp", MF::ACCEPTING_ORDERS_TIMESTAMP},
            {"deployingTimestamp", MF::DEPLOYING_TIMESTAMP},
            {"eventStartTime", MF::EVENT_START_TIME},
            // UMA
            {"umaResolutionStatus", MF::UMA_RESOLUTION_STATUS},
            {"umaEndDate", MF::UMA_END_DATE}, {"umaBond", MF::UMA_BOND},
            {"umaReward", MF::UMA_REWARD},
            // Fees
            {"makerBaseFee", MF::MAKER_BASE_FEE}, {"takerBaseFee", MF::TAKER_BASE_FEE},
            {"fee", MF::FEE}, {"customLiveness", MF::CUSTOM_LIVENESS},
            // Sports
            {"gameId", MF::GAME_ID}, {"sportsMarketType", MF::SPORTS_MARKET_TYPE},
            {"line", MF::LINE}, {"secondsDelay", MF::SECONDS_DELAY},
            {"teamAID", MF::TEAM_A_ID}, {"teamBID", MF::TEAM_B_ID},
            // Trading metrics
            {"spread", MF::SPREAD}, {"bestBid", MF::BEST_BID},
            {"bestAsk", MF::BEST_ASK}, {"lastTradePrice", MF::LAST_TRADE_PRICE},
            {"competitive", MF::COMPETITIVE}, {"score", MF::SCORE},
            // Rewards
            {"rewardsMinSize", MF::REWARDS_MIN_SIZE}, {"rewardsMaxSpread", MF::REWARDS_MAX_SPREAD},
            // Resolution
            {"resolvedBy", MF::RESOLVED_BY}, {"submitted_by", MF::SUBMITTED_BY},
            {"resolutionSource", MF::RESOLUTION_SOURCE},
            // Neg risk IDs
            {"negRiskMarketID", MF::NEG_RISK_MARKET_ID},
            {"negRiskRequestID", MF::NEG_RISK_REQUEST_ID},
            // Grouping
            {"groupItemTitle", MF::GROUP_ITEM_TITLE},
            {"groupItemThreshold", MF::GROUP_ITEM_THRESHOLD},
            {"groupItemRange", MF::GROUP_ITEM_RANGE},
            {"marketGroup", MF::MARKET_GROUP}, {"curationOrder", MF::CURATION_ORDER},
            // Price changes
            {"oneDayPriceChange", MF::ONE_DAY_PRICE_CHANGE},
            {"oneHourPriceChange", MF::ONE_HOUR_PRICE_CHANGE},
            {"oneWeekPriceChange", MF::ONE_WEEK_PRICE_CHANGE},
            {"oneMonthPriceChange", MF::ONE_MONTH_PRICE_CHANGE},
            {"oneYearPriceChange", MF::ONE_YEAR_PRICE_CHANGE},
            // Extra strings
            {"marketMakerAddress", MF::MARKET_MAKER_ADDRESS},
            {"marketType", MF::MARKET_TYPE}, {"formatType", MF::FORMAT_TYPE},
            {"ammType", MF::AMM_TYPE}, {"denominationToken", MF::DENOMINATION_TOKEN},
            {"creator", MF::CREATOR}, {"pastSlugs", MF::PAST_SLUGS},
            {"shortOutcomes", MF::SHORT_OUTCOMES},
            // Tags
            {"tags", MF::TAGS},
        };
        return map;
    }

    // Single-pass O(n) parser with hashmap dispatch.
    // Iterates all fields once, looks up MF enum, dispatches.
    // Arena-backed: all string_views point into arena memory.
    static simdjson::error_code parse_market(simdjson::ondemand::object& obj, GammaMarket& m, Arena& arena) {
        const auto& fmap = market_field_map();

        for (auto field : obj) {
            std::string_view key;
            auto err = field.unescaped_key().get(key);
            if (err) return err;
            simdjson::ondemand::value val = field.value();

            auto it = fmap.find(key);
            if (it == fmap.end()) continue;  // unknown fields silently skipped

            switch (it->second) {
            // === Identifiers (string_view via arena) ===
            case MF::ID:           { std::string_view sv; if (!val.get_string().get(sv)) m.id = arena.copy_string(sv); break; }
            case MF::QUESTION:     { std::string_view sv; if (!val.get_string().get(sv)) m.question = arena.copy_string(sv); break; }
            case MF::SLUG:         { std::string_view sv; if (!val.get_string().get(sv)) m.slug = arena.copy_string(sv); break; }
            // === Identifiers (HexHash — inline storage, no arena needed) ===
            case MF::CONDITION_ID: { std::string_view sv; if (!val.get_string().get(sv) && sv.size() <= 66) m.condition_id = HexHash(sv); break; }
            case MF::QUESTION_ID:  { std::string_view sv; if (!val.get_string().get(sv) && sv.size() <= 66) m.question_id = HexHash(sv); break; }

            // === Display (string_view via arena) ===
            case MF::DESCRIPTION: { std::string_view sv; if (!val.get_string().get(sv)) m.description = arena.copy_string(sv); break; }
            case MF::IMAGE:       { std::string_view sv; if (!val.get_string().get(sv)) m.image = arena.copy_string(sv); break; }
            case MF::ICON:        { std::string_view sv; if (!val.get_string().get(sv)) m.icon = arena.copy_string(sv); break; }
            case MF::CATEGORY:    { std::string_view sv; if (!val.get_string().get(sv)) m.category = arena.copy_string(sv); break; }

            // === Outcomes (string_view via arena) ===
            case MF::OUTCOMES:       { std::string_view sv; if (!val.get_string().get(sv)) m.outcomes = arena.copy_string(sv); break; }
            case MF::OUTCOME_PRICES: { std::string_view sv; if (!val.get_string().get(sv)) m.outcome_prices = arena.copy_string(sv); break; }
            case MF::CLOB_TOKEN_IDS: { std::string_view sv; if (!val.get_string().get(sv)) m.clob_token_ids = arena.copy_string(sv); break; }

            // === Bool flags (packed via set_flag) ===
            case MF::ACTIVE:                { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_ACTIVE, v); break; }
            case MF::CLOSED:                { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_CLOSED, v); break; }
            case MF::ARCHIVED:              { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_ARCHIVED, v); break; }
            case MF::ACCEPTING_ORDERS:      { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_ACCEPTING_ORDERS, v); break; }
            case MF::NEG_RISK:              { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_NEG_RISK, v); break; }
            case MF::NEW_MARKET:            { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_NEW, v); break; }
            case MF::FEATURED:              { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_FEATURED, v); break; }
            case MF::RESTRICTED:            { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_RESTRICTED, v); break; }
            case MF::READY:                 { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_READY, v); break; }
            case MF::FUNDED:                { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_FUNDED, v); break; }
            case MF::WIDE_FORMAT:           { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_WIDE_FORMAT, v); break; }
            case MF::COMMENTS_ENABLED:      { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_COMMENTS_ENABLED, v); break; }
            case MF::NOTIFICATIONS_ENABLED: { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_NOTIFICATIONS_ENABLED, v); break; }
            case MF::AUTO_ACTIVE:           { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_AUTO_ACTIVE, v); break; }
            case MF::AUTO_RESOLVED:         { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_AUTO_RESOLVED, v); break; }
            case MF::PENDING_DEPLOYMENT:    { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_PENDING_DEPLOYMENT, v); break; }
            case MF::DEPLOYING:             { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_DEPLOYING, v); break; }
            case MF::FPMM_LIVE:             { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_FPMM_LIVE, v); break; }
            case MF::MANUAL_ACTIVATION:     { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_MANUAL_ACTIVATION, v); break; }
            case MF::CLEAR_BOOK_ON_START:   { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_CLEAR_BOOK_ON_START, v); break; }
            case MF::NEG_RISK_OTHER:        { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_NEG_RISK_OTHER, v); break; }
            case MF::CYOM:                  { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_CYOM, v); break; }
            case MF::RFQ_ENABLED:           { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_RFQ_ENABLED, v); break; }
            case MF::ENABLE_ORDER_BOOK:     { bool v; if (!val.get_bool().get(v)) m.set_flag(GammaMarket::F_ENABLE_ORDER_BOOK, v); break; }

            // === Volume / Liquidity (direct double, NaN = absent) ===
            case MF::VOLUME_NUM:       { double v; if (!val.get_double().get(v)) m.volume_num = v; break; }
            case MF::LIQUIDITY_NUM:    { double v; if (!val.get_double().get(v)) m.liquidity_num = v; break; }
            case MF::VOLUME_24HR:      { double v; if (!val.get_double().get(v)) m.volume_24hr = v; break; }
            case MF::VOLUME_1WK:       { double v; if (!val.get_double().get(v)) m.volume_1wk = v; break; }
            case MF::VOLUME_1MO:       { double v; if (!val.get_double().get(v)) m.volume_1mo = v; break; }
            case MF::VOLUME_1YR:       { double v; if (!val.get_double().get(v)) m.volume_1yr = v; break; }
            case MF::VOLUME_CLOB:      { double v; if (!val.get_double().get(v)) m.volume_clob = v; break; }
            case MF::VOLUME_AMM:       { double v; if (!val.get_double().get(v)) m.volume_amm = v; break; }
            case MF::VOLUME_24HR_CLOB: { double v; if (!val.get_double().get(v)) m.volume_24hr_clob = v; break; }
            case MF::VOLUME_1WK_CLOB:  { double v; if (!val.get_double().get(v)) m.volume_1wk_clob = v; break; }
            case MF::VOLUME_1MO_CLOB:  { double v; if (!val.get_double().get(v)) m.volume_1mo_clob = v; break; }
            case MF::VOLUME_1YR_CLOB:  { double v; if (!val.get_double().get(v)) m.volume_1yr_clob = v; break; }
            case MF::VOLUME_24HR_AMM:  { double v; if (!val.get_double().get(v)) m.volume_24hr_amm = v; break; }
            case MF::VOLUME_1WK_AMM:   { double v; if (!val.get_double().get(v)) m.volume_1wk_amm = v; break; }
            case MF::VOLUME_1MO_AMM:   { double v; if (!val.get_double().get(v)) m.volume_1mo_amm = v; break; }
            case MF::VOLUME_1YR_AMM:   { double v; if (!val.get_double().get(v)) m.volume_1yr_amm = v; break; }
            case MF::LIQUIDITY_CLOB:   { double v; if (!val.get_double().get(v)) m.liquidity_clob = v; break; }
            case MF::LIQUIDITY_AMM:    { double v; if (!val.get_double().get(v)) m.liquidity_amm = v; break; }

            // === Order book ===
            case MF::ORDER_PRICE_MIN_TICK_SIZE: { double v; if (!val.get_double().get(v)) m.order_price_min_tick_size = v; break; }
            case MF::ORDER_MIN_SIZE:            { double v; if (!val.get_double().get(v)) m.order_min_size = v; break; }

            // === Timestamps (string_view via arena) ===
            case MF::END_DATE:                    { std::string_view sv; if (!val.get_string().get(sv)) m.end_date = arena.copy_string(sv); break; }
            case MF::START_DATE:                  { std::string_view sv; if (!val.get_string().get(sv)) m.start_date = arena.copy_string(sv); break; }
            case MF::CREATED_AT:                  { std::string_view sv; if (!val.get_string().get(sv)) m.created_at = arena.copy_string(sv); break; }
            case MF::UPDATED_AT:                  { std::string_view sv; if (!val.get_string().get(sv)) m.updated_at = arena.copy_string(sv); break; }
            case MF::CLOSED_TIME:                 { std::string_view sv; if (!val.get_string().get(sv)) m.closed_time = arena.copy_string(sv); break; }
            case MF::GAME_START_TIME:             { std::string_view sv; if (!val.get_string().get(sv)) m.game_start_time = arena.copy_string(sv); break; }
            case MF::READY_TIMESTAMP:             { std::string_view sv; if (!val.get_string().get(sv)) m.ready_timestamp = arena.copy_string(sv); break; }
            case MF::FUNDED_TIMESTAMP:            { std::string_view sv; if (!val.get_string().get(sv)) m.funded_timestamp = arena.copy_string(sv); break; }
            case MF::ACCEPTING_ORDERS_TIMESTAMP:  { std::string_view sv; if (!val.get_string().get(sv)) m.accepting_orders_timestamp = arena.copy_string(sv); break; }
            case MF::DEPLOYING_TIMESTAMP:         { std::string_view sv; if (!val.get_string().get(sv)) m.deploying_timestamp = arena.copy_string(sv); break; }
            case MF::EVENT_START_TIME:            { std::string_view sv; if (!val.get_string().get(sv)) m.event_start_time = arena.copy_string(sv); break; }

            // === UMA ===
            case MF::UMA_RESOLUTION_STATUS: { std::string_view sv; if (!val.get_string().get(sv)) m.uma_resolution_status = arena.copy_string(sv); break; }
            case MF::UMA_END_DATE:          { std::string_view sv; if (!val.get_string().get(sv)) m.uma_end_date = arena.copy_string(sv); break; }
            case MF::UMA_BOND:              { std::string_view sv; if (!val.get_string().get(sv)) m.uma_bond = arena.copy_string(sv); break; }
            case MF::UMA_REWARD:            { double v; if (!val.get_double().get(v)) m.uma_reward = v; break; }

            // === Fees ===
            case MF::MAKER_BASE_FEE:   { double v; if (!val.get_double().get(v)) m.maker_base_fee = v; break; }
            case MF::TAKER_BASE_FEE:   { double v; if (!val.get_double().get(v)) m.taker_base_fee = v; break; }
            case MF::FEE:              { std::string_view sv; if (!val.get_string().get(sv)) m.fee = arena.copy_string(sv); break; }
            case MF::CUSTOM_LIVENESS:  { int64_t v; if (!val.get_int64().get(v)) m.custom_liveness = static_cast<int>(v); break; }

            // === Sports ===
            case MF::GAME_ID:            { std::string_view sv; if (!val.get_string().get(sv)) m.game_id = arena.copy_string(sv); break; }
            case MF::SPORTS_MARKET_TYPE: { std::string_view sv; if (!val.get_string().get(sv)) m.sports_market_type = arena.copy_string(sv); break; }
            case MF::LINE:               { std::string_view sv; if (!val.get_string().get(sv)) m.line = arena.copy_string(sv); break; }
            case MF::SECONDS_DELAY:      { int64_t v; if (!val.get_int64().get(v)) m.seconds_delay = static_cast<int>(v); break; }
            case MF::TEAM_A_ID:          { std::string_view sv; if (!val.get_string().get(sv)) m.team_a_id = arena.copy_string(sv); break; }
            case MF::TEAM_B_ID:          { std::string_view sv; if (!val.get_string().get(sv)) m.team_b_id = arena.copy_string(sv); break; }

            // === Trading metrics ===
            case MF::SPREAD:           { double v; if (!val.get_double().get(v)) m.spread = v; break; }
            case MF::BEST_BID:         { double v; if (!val.get_double().get(v)) m.best_bid = v; break; }
            case MF::BEST_ASK:         { double v; if (!val.get_double().get(v)) m.best_ask = v; break; }
            case MF::LAST_TRADE_PRICE: { double v; if (!val.get_double().get(v)) m.last_trade_price = v; break; }
            case MF::COMPETITIVE:      { double v; if (!val.get_double().get(v)) m.competitive = v; break; }
            case MF::SCORE:            { int64_t v; if (!val.get_int64().get(v)) m.score = static_cast<int>(v); break; }

            // === Rewards ===
            case MF::REWARDS_MIN_SIZE:   { double v; if (!val.get_double().get(v)) m.rewards_min_size = v; break; }
            case MF::REWARDS_MAX_SPREAD: { double v; if (!val.get_double().get(v)) m.rewards_max_spread = v; break; }

            // === Resolution ===
            case MF::RESOLVED_BY:       { std::string_view sv; if (!val.get_string().get(sv)) m.resolved_by = arena.copy_string(sv); break; }
            case MF::SUBMITTED_BY:      { std::string_view sv; if (!val.get_string().get(sv)) m.submitted_by = arena.copy_string(sv); break; }
            case MF::RESOLUTION_SOURCE: { std::string_view sv; if (!val.get_string().get(sv)) m.resolution_source = arena.copy_string(sv); break; }

            // === Neg risk IDs (HexHash — inline storage) ===
            case MF::NEG_RISK_MARKET_ID:  { std::string_view sv; if (!val.get_string().get(sv) && sv.size() <= 66) m.neg_risk_market_id = HexHash(sv); break; }
            case MF::NEG_RISK_REQUEST_ID: { std::string_view sv; if (!val.get_string().get(sv) && sv.size() <= 66) m.neg_risk_request_id = HexHash(sv); break; }

            // === Grouping ===
            case MF::GROUP_ITEM_TITLE:     { std::string_view sv; if (!val.get_string().get(sv)) m.group_item_title = arena.copy_string(sv); break; }
            case MF::GROUP_ITEM_THRESHOLD: { std::string_view sv; if (!val.get_string().get(sv)) m.group_item_threshold = arena.copy_string(sv); break; }
            case MF::GROUP_ITEM_RANGE:     { std::string_view sv; if (!val.get_string().get(sv)) m.group_item_range = arena.copy_string(sv); break; }
            case MF::MARKET_GROUP:         { int64_t v; if (!val.get_int64().get(v)) m.market_group = static_cast<int>(v); break; }
            case MF::CURATION_ORDER:       { int64_t v; if (!val.get_int64().get(v)) m.curation_order = static_cast<int>(v); break; }

            // === Price changes ===
            case MF::ONE_DAY_PRICE_CHANGE:   { double v; if (!val.get_double().get(v)) m.one_day_price_change = v; break; }
            case MF::ONE_HOUR_PRICE_CHANGE:  { double v; if (!val.get_double().get(v)) m.one_hour_price_change = v; break; }
            case MF::ONE_WEEK_PRICE_CHANGE:  { double v; if (!val.get_double().get(v)) m.one_week_price_change = v; break; }
            case MF::ONE_MONTH_PRICE_CHANGE: { double v; if (!val.get_double().get(v)) m.one_month_price_change = v; break; }
            case MF::ONE_YEAR_PRICE_CHANGE:  { double v; if (!val.get_double().get(v)) m.one_year_price_change = v; break; }

            // === Extra strings ===
            case MF::MARKET_MAKER_ADDRESS: { std::string_view sv; if (!val.get_string().get(sv)) m.market_maker_address = arena.copy_string(sv); break; }
            case MF::MARKET_TYPE:          { std::string_view sv; if (!val.get_string().get(sv)) m.market_type = arena.copy_string(sv); break; }
            case MF::FORMAT_TYPE:          { std::string_view sv; if (!val.get_string().get(sv)) m.format_type = arena.copy_string(sv); break; }
            case MF::AMM_TYPE:             { std::string_view sv; if (!val.get_string().get(sv)) m.amm_type = arena.copy_string(sv); break; }
            case MF::DENOMINATION_TOKEN:   { std::string_view sv; if (!val.get_string().get(sv)) m.denomination_token = arena.copy_string(sv); break; }
            case MF::CREATOR:             { std::string_view sv; if (!val.get_string().get(sv)) m.creator = arena.copy_string(sv); break; }
            case MF::PAST_SLUGS:          { std::string_view sv; if (!val.get_string().get(sv)) m.past_slugs = arena.copy_string(sv); break; }
            case MF::SHORT_OUTCOMES:      { std::string_view sv; if (!val.get_string().get(sv)) m.short_outcomes = arena.copy_string(sv); break; }

            // === Tags (nested array of objects) ===
            case MF::TAGS: {
                simdjson::ondemand::array arr;
                if (!val.get_array().get(arr)) {
                    for (auto elem : arr) {
                        simdjson::ondemand::object tobj;
                        if (!elem.get_object().get(tobj)) {
                            GammaTag tag{};
                            parse_tag(tobj, tag, arena);
                            m.tags.push_back(std::move(tag));
                        }
                    }
                }
                break;
            }
            } // switch
        }
        return simdjson::SUCCESS;
    }

    static simdjson::error_code parse_event(simdjson::ondemand::object& obj, GammaEvent& ev, Arena& arena) {
        for (auto field : obj) {
            std::string_view key;
            auto err = field.unescaped_key().get(key);
            if (err) return err;
            simdjson::ondemand::value val = field.value();

            if (key == "id")               { std::string_view sv; if (!val.get_string().get(sv)) ev.id = arena.copy_string(sv); }
            else if (key == "ticker")      { std::string_view sv; if (!val.get_string().get(sv)) ev.ticker = arena.copy_string(sv); }
            else if (key == "slug")        { std::string_view sv; if (!val.get_string().get(sv)) ev.slug = arena.copy_string(sv); }
            else if (key == "title")       { std::string_view sv; if (!val.get_string().get(sv)) ev.title = arena.copy_string(sv); }
            else if (key == "description") { std::string_view sv; if (!val.get_string().get(sv)) ev.description = arena.copy_string(sv); }
            else if (key == "startDate")   { std::string_view sv; if (!val.get_string().get(sv)) ev.start_date = arena.copy_string(sv); }
            else if (key == "endDate")     { std::string_view sv; if (!val.get_string().get(sv)) ev.end_date = arena.copy_string(sv); }
            else if (key == "createdAt")   { std::string_view sv; if (!val.get_string().get(sv)) ev.created_at = arena.copy_string(sv); }
            else if (key == "updatedAt")   { std::string_view sv; if (!val.get_string().get(sv)) ev.updated_at = arena.copy_string(sv); }
            else if (key == "image")       { std::string_view sv; if (!val.get_string().get(sv)) ev.image = arena.copy_string(sv); }
            else if (key == "icon")        { std::string_view sv; if (!val.get_string().get(sv)) ev.icon = arena.copy_string(sv); }
            else if (key == "category")    { std::string_view sv; if (!val.get_string().get(sv)) ev.category = arena.copy_string(sv); }
            else if (key == "resolutionSource") { std::string_view sv; if (!val.get_string().get(sv)) ev.resolution_source = arena.copy_string(sv); }
            else if (key == "closedTime")  { std::string_view sv; if (!val.get_string().get(sv)) ev.closed_time = arena.copy_string(sv); }
            // Bools via set_flag
            else if (key == "active")           { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_ACTIVE, v); }
            else if (key == "closed")           { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_CLOSED, v); }
            else if (key == "archived")         { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_ARCHIVED, v); }
            else if (key == "featured")         { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_FEATURED, v); }
            else if (key == "restricted")       { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_RESTRICTED, v); }
            else if (key == "negRisk")          { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_NEG_RISK, v); }
            else if (key == "cyom")             { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_CYOM, v); }
            else if (key == "enableOrderBook")  { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_ENABLE_ORDER_BOOK, v); }
            else if (key == "new")              { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_NEW, v); }
            else if (key == "commentsEnabled")  { bool v; if (!val.get_bool().get(v)) ev.set_flag(GammaEvent::F_COMMENTS_ENABLED, v); }
            // Doubles (NaN = absent)
            else if (key == "volume")         { double v; if (!val.get_double().get(v)) ev.volume = v; }
            else if (key == "liquidity")      { double v; if (!val.get_double().get(v)) ev.liquidity = v; }
            else if (key == "openInterest")   { double v; if (!val.get_double().get(v)) ev.open_interest = v; }
            else if (key == "volume24hr")     { double v; if (!val.get_double().get(v)) ev.volume_24hr = v; }
            else if (key == "volume1wk")      { double v; if (!val.get_double().get(v)) ev.volume_1wk = v; }
            else if (key == "volume1mo")      { double v; if (!val.get_double().get(v)) ev.volume_1mo = v; }
            else if (key == "volume1yr")      { double v; if (!val.get_double().get(v)) ev.volume_1yr = v; }
            else if (key == "competitive")    { double v; if (!val.get_double().get(v)) ev.competitive = v; }
            else if (key == "liquidityAmm")   { double v; if (!val.get_double().get(v)) ev.liquidity_amm = v; }
            else if (key == "liquidityClob")  { double v; if (!val.get_double().get(v)) ev.liquidity_clob = v; }
            // HexHash
            else if (key == "negRiskMarketID") { std::string_view sv; if (!val.get_string().get(sv) && sv.size() <= 66) ev.neg_risk_market_id = HexHash(sv); }
            // Ints (-1 = absent)
            else if (key == "negRiskFeeBips") { int64_t v; if (!val.get_int64().get(v)) ev.neg_risk_fee_bips = static_cast<int>(v); }
            else if (key == "commentCount")   { int64_t v; if (!val.get_int64().get(v)) ev.comment_count = static_cast<int>(v); }
            // Nested markets
            else if (key == "markets") {
                simdjson::ondemand::array arr;
                if (!val.get_array().get(arr)) {
                    for (auto elem : arr) {
                        simdjson::ondemand::object mobj;
                        if (!elem.get_object().get(mobj)) {
                            auto& mkt = ev.markets.emplace_back();
                            auto merr = parse_market(mobj, mkt, arena);
                            if (merr) return merr;
                        }
                    }
                }
            }
            // Nested tags — reuse parse_tag for consistency
            else if (key == "tags") {
                simdjson::ondemand::array arr;
                if (!val.get_array().get(arr)) {
                    for (auto elem : arr) {
                        simdjson::ondemand::object tobj;
                        if (!elem.get_object().get(tobj)) {
                            GammaTag tag{};
                            parse_tag(tobj, tag, arena);
                            ev.tags.push_back(std::move(tag));
                        }
                    }
                }
            }
        }
        return simdjson::SUCCESS;
    }

    static simdjson::error_code parse_tag(simdjson::ondemand::object& obj, GammaTag& t, Arena& arena) {
        for (auto field : obj) {
            std::string_view key;
            auto err = field.unescaped_key().get(key);
            if (err) return err;
            simdjson::ondemand::value val = field.value();

            if (key == "id") {
                std::string_view sv;
                if (!val.get_string().get(sv)) std::from_chars(sv.data(), sv.data() + sv.size(), t.id);
                else { int64_t v; if (!val.get_int64().get(v)) t.id = static_cast<int>(v); }
            }
            else if (key == "label")     { std::string_view sv; if (!val.get_string().get(sv)) t.label = arena.copy_string(sv); }
            else if (key == "slug")      { std::string_view sv; if (!val.get_string().get(sv)) t.slug = arena.copy_string(sv); }
            else if (key == "forceShow") { bool v; if (!val.get_bool().get(v)) t.force_show = v; }
            else if (key == "forceHide") { bool v; if (!val.get_bool().get(v)) t.force_hide = v; }
            else if (key == "isCarousel") { bool v; if (!val.get_bool().get(v)) t.is_carousel = v; }
        }
        return simdjson::SUCCESS;
    }

    static simdjson::error_code parse_series(simdjson::ondemand::object& obj, GammaSeries& s, Arena& arena) {
        for (auto field : obj) {
            std::string_view key;
            auto err = field.unescaped_key().get(key);
            if (err) return err;
            simdjson::ondemand::value val = field.value();

            if (key == "id")               { std::string_view sv; if (!val.get_string().get(sv)) s.id = arena.copy_string(sv); }
            else if (key == "ticker")      { std::string_view sv; if (!val.get_string().get(sv)) s.ticker = arena.copy_string(sv); }
            else if (key == "slug")        { std::string_view sv; if (!val.get_string().get(sv)) s.slug = arena.copy_string(sv); }
            else if (key == "title")       { std::string_view sv; if (!val.get_string().get(sv)) s.title = arena.copy_string(sv); }
            else if (key == "subtitle")    { std::string_view sv; if (!val.get_string().get(sv)) s.subtitle = arena.copy_string(sv); }
            else if (key == "description") { std::string_view sv; if (!val.get_string().get(sv)) s.description = arena.copy_string(sv); }
            else if (key == "image")       { std::string_view sv; if (!val.get_string().get(sv)) s.image = arena.copy_string(sv); }
            else if (key == "icon")        { std::string_view sv; if (!val.get_string().get(sv)) s.icon = arena.copy_string(sv); }
            else if (key == "active")      { bool v; if (!val.get_bool().get(v)) s.active = v; }
            else if (key == "closed")      { bool v; if (!val.get_bool().get(v)) s.closed = v; }
            else if (key == "archived")    { bool v; if (!val.get_bool().get(v)) s.archived = v; }
            else if (key == "volume")      { double v; if (!val.get_double().get(v)) s.volume = v; }
            else if (key == "liquidity")   { double v; if (!val.get_double().get(v)) s.liquidity = v; }
        }
        return simdjson::SUCCESS;
    }

    static simdjson::error_code parse_team(simdjson::ondemand::object& obj, GammaTeam& t, Arena& arena) {
        for (auto field : obj) {
            std::string_view key;
            auto err = field.unescaped_key().get(key);
            if (err) return err;
            simdjson::ondemand::value val = field.value();

            if (key == "id") {
                std::string_view sv;
                if (!val.get_string().get(sv)) std::from_chars(sv.data(), sv.data() + sv.size(), t.id);
                else { int64_t v; if (!val.get_int64().get(v)) t.id = static_cast<int>(v); }
            }
            else if (key == "name")         { std::string_view sv; if (!val.get_string().get(sv)) t.name = arena.copy_string(sv); }
            else if (key == "league")       { std::string_view sv; if (!val.get_string().get(sv)) t.league = arena.copy_string(sv); }
            else if (key == "record")       { std::string_view sv; if (!val.get_string().get(sv)) t.record = arena.copy_string(sv); }
            else if (key == "logo")         { std::string_view sv; if (!val.get_string().get(sv)) t.logo = arena.copy_string(sv); }
            else if (key == "abbreviation") { std::string_view sv; if (!val.get_string().get(sv)) t.abbreviation = arena.copy_string(sv); }
            else if (key == "alias")        { std::string_view sv; if (!val.get_string().get(sv)) t.alias = arena.copy_string(sv); }
        }
        return simdjson::SUCCESS;
    }

private:
    // Generic GET -> parse JSON array (On-Demand, streaming, arena-backed).
    template<typename T>
    Result<ArenaResult<std::vector<T>>> get_array(std::string_view path,
                                                   const QueryParams& params,
                                                   ParseFn<T> parse_fn) {
        auto resp = http_.get(path, {}, params);
        if (!resp) return std::unexpected(resp.error());

        resp->reserve(resp->size() + simdjson::SIMDJSON_PADDING);

        Arena arena(resp->size());

        auto doc = parser_.parse(*resp);
        if (doc.error())
            return std::unexpected(Error::internal(
                std::string("JSON parse: ") + simdjson::error_message(doc.error())));

        std::vector<T> result;

        simdjson::ondemand::array arr;
        auto err = doc.value_unsafe().get_array().get(arr);
        if (err)
            return std::unexpected(Error::internal("Expected JSON array"));

        auto estimated = resp->size() / 200;
        if (estimated > 0) result.reserve(estimated);

        for (auto elem : arr) {
            simdjson::ondemand::object obj;
            if ((err = elem.get_object().get(obj)))
                return std::unexpected(Error::internal("Array element not object"));
            auto& item = result.emplace_back();
            if ((err = parse_fn(obj, item, arena)))
                return std::unexpected(Error::internal(
                    std::string("Parse field: ") + simdjson::error_message(err)));
        }
        return ArenaResult<std::vector<T>>(std::move(result), std::move(arena));
    }

    template<typename T>
    Result<ArenaResult<T>> get_one(std::string_view path,
                                    const QueryParams& params,
                                    ParseFn<T> parse_fn) {
        auto resp = http_.get(path, {}, params);
        if (!resp) return std::unexpected(resp.error());

        resp->reserve(resp->size() + simdjson::SIMDJSON_PADDING);

        Arena arena(resp->size());

        auto doc = parser_.parse(*resp);
        if (doc.error())
            return std::unexpected(Error::internal(
                std::string("JSON parse: ") + simdjson::error_message(doc.error())));

        T result{};
        simdjson::ondemand::object obj;
        auto err = doc.value_unsafe().get_object().get(obj);
        if (err)
            return std::unexpected(Error::internal("Expected JSON object"));

        if ((err = parse_fn(obj, result, arena)))
            return std::unexpected(Error::internal(
                std::string("Parse field: ") + simdjson::error_message(err)));

        return ArenaResult<T>(std::move(result), std::move(arena));
    }

    // Auto-pagination with arena absorb().
    // Each page gets its own arena; combined arena absorbs all page arenas
    // so string_views from every page remain valid.
    template<typename T, typename Fn>
    Result<ArenaResult<std::vector<T>>> paginate(Fn&& fetch, int limit, int delay_ms, int max_pages = 0) {
        if (limit > 500) limit = 500;
        Arena combined(0);
        std::vector<T> all;
        int offset = 0, pages = 0;
        for (;;) {
            auto page = fetch(limit, offset);
            if (!page) return std::unexpected(page.error());
            auto count = static_cast<int>(page->data.size());
            all.reserve(all.size() + count);
            for (auto& item : page->data)
                all.push_back(std::move(item));
            combined.absorb(std::move(page->arena));
            if (count < limit) break;
            offset += count;
            if (++pages >= max_pages && max_pages > 0) break;
            if (delay_ms > 0) { struct timespec ts{delay_ms/1000,(delay_ms%1000)*1000000L}; nanosleep(&ts,nullptr); }
        }
        return ArenaResult<std::vector<T>>(std::move(all), std::move(combined));
    }

    // Streaming: call fn for each element, discard page after.
    // string_view in item valid only during fn call.
    //
    // Callback signature: void(const T&)  — always continues
    //                     bool(const T&)  — return false to stop early
    template<typename T, typename FetchFn, typename Fn>
    Result<void> for_each_impl(FetchFn&& fetch, Fn&& fn,
                                int limit, int delay_ms, int max_pages) {
        if (limit > 500) limit = 500;
        int offset = 0, pages = 0;
        for (;;) {
            auto page = fetch(limit, offset);
            if (!page) return std::unexpected(page.error());
            for (const auto& item : page->data) {
                if constexpr (std::is_same_v<decltype(fn(item)), bool>) {
                    if (!fn(item)) return {};
                } else {
                    fn(item);
                }
            }
            auto count = static_cast<int>(page->data.size());
            if (count < limit) break;
            offset += count;
            if (++pages >= max_pages && max_pages > 0) break;
            if (delay_ms > 0) { struct timespec ts{delay_ms/1000,(delay_ms%1000)*1000000L}; nanosleep(&ts,nullptr); }
        }
        return {};
    }

    // Filtered pagination: keep only matching elements. All arenas absorbed.
    template<typename T, typename FetchFn, typename Pred>
    Result<ArenaResult<std::vector<T>>> filter_paginate(FetchFn&& fetch, Pred&& pred,
                                                         int limit, int delay_ms, int max_pages) {
        if (limit > 500) limit = 500;
        Arena combined(0);
        std::vector<T> result;
        int offset = 0, pages = 0;
        for (;;) {
            auto page = fetch(limit, offset);
            if (!page) return std::unexpected(page.error());
            auto count = static_cast<int>(page->data.size());
            for (auto& item : page->data) {
                if (pred(static_cast<const T&>(item)))
                    result.push_back(std::move(item));
            }
            combined.absorb(std::move(page->arena));
            if (count < limit) break;
            offset += count;
            if (++pages >= max_pages && max_pages > 0) break;
            if (delay_ms > 0) { struct timespec ts{delay_ms/1000,(delay_ms%1000)*1000000L}; nanosleep(&ts,nullptr); }
        }
        return ArenaResult<std::vector<T>>(std::move(result), std::move(combined));
    }

    HttpClient http_;
    json::JsonParser parser_;  // On-Demand, reused across calls
};

} // namespace polymarket
