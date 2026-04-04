#pragma once

#include <polymarket/query_params.hpp>
#include <optional>
#include <string>
#include <vector>

namespace polymarket {


// Gamma API market filter — mirrors Rust SDK MarketsRequest.
// All fields optional. Empty = no filter applied.
// Vec fields use repeated params: id=1&id=2 (not comma-separated).
struct MarketsFilter {
    std::optional<int>         limit;
    std::optional<int>         offset;
    std::optional<std::string> order;      // "volume", "liquidity", "endDate", etc.
    std::optional<bool>        ascending;

    std::vector<std::string>   id;            // Rust SDK: Vec<String>
    std::vector<std::string>   slug;
    std::vector<std::string>   clob_token_ids;
    std::vector<std::string>   condition_ids;
    std::vector<std::string>   question_ids;
    std::vector<std::string>   market_maker_address;

    std::optional<double>      liquidity_num_min;
    std::optional<double>      liquidity_num_max;
    std::optional<double>      volume_num_min;
    std::optional<double>      volume_num_max;

    std::optional<std::string> start_date_min;  // ISO 8601
    std::optional<std::string> start_date_max;
    std::optional<std::string> end_date_min;
    std::optional<std::string> end_date_max;

    std::optional<std::string> tag_id;       // Rust SDK: Option<String>. Server-side filter.
    std::optional<bool>        related_tags;
    std::optional<bool>        include_tag;
    std::optional<bool>        cyom;
    std::optional<bool>        closed;
    std::optional<bool>        active;       // Not in official API spec, but Strapi accepts it
    std::optional<bool>        archived;     // Not in official API spec, but Strapi accepts it
    std::optional<std::string> uma_resolution_status;
    std::optional<std::string> game_id;
    std::vector<std::string>   sports_market_types;
    std::optional<double>      rewards_min_size;

    // Serialize to QueryParams (Rust: ToQueryParams via serde_html_form)
    QueryParams to_query_params() const {
        QueryParams p;

        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        p.add_opt("order", order);
        p.add_opt("ascending", ascending);

        for (auto& v : id)                   p.add("id", v);
        for (auto& v : slug)                 p.add("slug", v);
        for (auto& v : clob_token_ids)       p.add("clob_token_ids", v);
        for (auto& v : condition_ids)        p.add("condition_ids", v);
        for (auto& v : question_ids)         p.add("question_ids", v);
        for (auto& v : market_maker_address) p.add("market_maker_address", v);

        p.add_opt("liquidity_num_min", liquidity_num_min);
        p.add_opt("liquidity_num_max", liquidity_num_max);
        p.add_opt("volume_num_min", volume_num_min);
        p.add_opt("volume_num_max", volume_num_max);

        p.add_opt("start_date_min", start_date_min);
        p.add_opt("start_date_max", start_date_max);
        p.add_opt("end_date_min", end_date_min);
        p.add_opt("end_date_max", end_date_max);

        p.add_opt("tag_id", tag_id);
        p.add_opt("include_tag", include_tag);
        p.add_opt("related_tags", related_tags);
        p.add_opt("cyom", cyom);
        p.add_opt("closed", closed);
        p.add_opt("active", active);
        p.add_opt("archived", archived);
        p.add_opt("uma_resolution_status", uma_resolution_status);
        p.add_opt("game_id", game_id);

        for (auto& v : sports_market_types) p.add("sports_market_types", v);

        p.add_opt("rewards_min_size", rewards_min_size);

        return p;
    }
};

// Gamma API events filter — mirrors Rust SDK EventsRequest.
struct EventsFilter {
    std::optional<int>         limit;
    std::optional<int>         offset;
    std::vector<std::string>   order;      // Vec in Rust (can have multiple sort fields)
    std::optional<bool>        ascending;

    std::vector<std::string>   id;
    std::optional<std::string> tag_id;       // Server-side filter.
    std::vector<std::string>   exclude_tag_id;
    std::vector<std::string>   slug;

    std::optional<std::string> tag_slug;
    std::optional<bool>        related_tags;
    std::optional<bool>        active;
    std::optional<bool>        archived;
    std::optional<bool>        featured;
    std::optional<bool>        cyom;
    std::optional<bool>        include_chat;
    std::optional<bool>        include_template;
    std::optional<std::string> recurrence;
    std::optional<bool>        closed;

    std::optional<double>      liquidity_min;
    std::optional<double>      liquidity_max;
    std::optional<double>      volume_min;
    std::optional<double>      volume_max;

    std::optional<std::string> start_date_min;
    std::optional<std::string> start_date_max;
    std::optional<std::string> end_date_min;
    std::optional<std::string> end_date_max;

    QueryParams to_query_params() const {
        QueryParams p;

        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        for (auto& v : order) p.add("order", v);
        p.add_opt("ascending", ascending);

        for (auto& v : id)             p.add("id", v);
        p.add_opt("tag_id", tag_id);
        for (auto& v : exclude_tag_id) p.add("exclude_tag_id", v);
        for (auto& v : slug)           p.add("slug", v);

        p.add_opt("tag_slug", tag_slug);
        p.add_opt("related_tags", related_tags);
        p.add_opt("active", active);
        p.add_opt("archived", archived);
        p.add_opt("featured", featured);
        p.add_opt("cyom", cyom);
        p.add_opt("include_chat", include_chat);
        p.add_opt("include_template", include_template);
        p.add_opt("recurrence", recurrence);
        p.add_opt("closed", closed);

        p.add_opt("liquidity_min", liquidity_min);
        p.add_opt("liquidity_max", liquidity_max);
        p.add_opt("volume_min", volume_min);
        p.add_opt("volume_max", volume_max);

        p.add_opt("start_date_min", start_date_min);
        p.add_opt("start_date_max", start_date_max);
        p.add_opt("end_date_min", end_date_min);
        p.add_opt("end_date_max", end_date_max);

        return p;
    }
};

// Gamma API search — mirrors Rust SDK SearchRequest.
struct SearchFilter {
    std::string                q;           // required
    std::optional<bool>        cache;
    std::optional<std::string> events_status;
    std::optional<int>         limit_per_type;
    std::optional<int>         page;
    std::vector<std::string>   events_tag;
    std::optional<int>         keep_closed_markets;
    std::optional<std::string> sort;
    std::optional<bool>        ascending;
    std::optional<bool>        search_tags;
    std::optional<bool>        search_profiles;
    std::optional<std::string> recurrence;
    std::vector<std::string>   exclude_tag_id;
    std::optional<bool>        optimized;

    QueryParams to_query_params() const {
        QueryParams p;
        p.add("q", q);
        p.add_opt("cache", cache);
        p.add_opt("events_status", events_status);
        p.add_opt("limit_per_type", limit_per_type);
        p.add_opt("page", page);
        for (auto& v : events_tag) p.add("events_tag", v);
        p.add_opt("keep_closed_markets", keep_closed_markets);
        p.add_opt("sort", sort);
        p.add_opt("ascending", ascending);
        p.add_opt("search_tags", search_tags);
        p.add_opt("search_profiles", search_profiles);
        p.add_opt("recurrence", recurrence);
        for (auto& v : exclude_tag_id) p.add("exclude_tag_id", v);
        p.add_opt("optimized", optimized);
        return p;
    }
};

// Simple request types for by-id/by-slug lookups
struct TagsFilter {
    std::optional<int>         limit;
    std::optional<int>         offset;
    std::optional<std::string> order;
    std::optional<bool>        ascending;
    std::optional<bool>        include_template;
    std::optional<bool>        is_carousel;

    QueryParams to_query_params() const {
        QueryParams p;
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        p.add_opt("order", order);
        p.add_opt("ascending", ascending);
        p.add_opt("include_template", include_template);
        p.add_opt("is_carousel", is_carousel);
        return p;
    }
};

} // namespace polymarket
