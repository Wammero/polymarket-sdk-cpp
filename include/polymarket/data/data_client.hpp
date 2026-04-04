#pragma once

// Data API client — positions, trades, leaderboard, activity, holders.
// Read-only, no authentication. Uses Glaze for JSON parsing.
// All field names use camelCase to match API JSON (Glaze auto-reflection).

#include <polymarket/config.hpp>
#include <polymarket/error.hpp>
#include <polymarket/http_client.hpp>
#include <polymarket/types/data.hpp>
#include <glaze/glaze.hpp>
#include <optional>
#include <string>
#include <vector>

namespace polymarket {

// Data API client (data-api.polymarket.com)
// Read-only, no authentication. Uses Glaze for JSON parsing.
class DataClient {
public:
    explicit DataClient(std::string host = std::string(DATA_API_URL))
        : http_(std::move(host)) {}

    // ============================================================
    // Health
    // ============================================================

    Result<std::string> health() { return http_.get(""); }

    // ============================================================
    // Positions
    // ============================================================

    Result<std::vector<Position>> positions(const std::string& address,
                                             std::optional<std::string> condition_id = {},
                                             std::optional<int> limit = {},
                                             std::optional<int> offset = {}) {
        QueryParams p;
        p.add("user", address);
        if (condition_id) p.add("condition_id", *condition_id);
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        return glaze_get_array<Position>("positions", p);
    }

    Result<std::vector<ClosedPosition>> closed_positions(const std::string& address,
                                                           std::optional<int> limit = {},
                                                           std::optional<int> offset = {}) {
        QueryParams p;
        p.add("user", address);
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        return glaze_get_array<ClosedPosition>("closed-positions", p);
    }

    // ============================================================
    // Trades
    // ============================================================

    Result<std::vector<DataTrade>> trades(std::optional<std::string> address = {},
                                           std::optional<std::string> condition_id = {},
                                           std::optional<std::string> asset = {},
                                           std::optional<int> limit = {},
                                           std::optional<int> offset = {},
                                           std::optional<std::string> before = {},
                                           std::optional<std::string> after = {}) {
        QueryParams p;
        if (address)      p.add("user", *address);
        if (condition_id) p.add("condition_id", *condition_id);
        if (asset)        p.add("asset", *asset);
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        if (before) p.add("before", *before);
        if (after)  p.add("after", *after);
        return glaze_get_array<DataTrade>("trades", p);
    }

    // ============================================================
    // Activity
    // ============================================================

    Result<std::vector<Activity>> activity(const std::string& address,
                                            std::optional<int> limit = {},
                                            std::optional<int> offset = {}) {
        QueryParams p;
        p.add("user", address);
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        return glaze_get_array<Activity>("activity", p);
    }

    // ============================================================
    // Holders
    // ============================================================

    Result<std::vector<TokenHolders>> holders(const std::string& market,
                                         int outcome_index,
                                         std::optional<int> limit = {},
                                         std::optional<int> offset = {}) {
        QueryParams p;
        p.add("market", market);
        p.add("outcome_index", std::to_string(outcome_index));
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        return glaze_get_array<TokenHolders>("holders", p);
    }

    // ============================================================
    // Portfolio value
    // ============================================================

    Result<std::vector<PortfolioValue>> value(const std::string& address) {
        QueryParams p;
        p.add("user", address);
        return glaze_get_array<PortfolioValue>("value", p);
    }

    // ============================================================
    // Traded count
    // ============================================================

    Result<Traded> traded(const std::string& address) {
        QueryParams p;
        p.add("user", address);
        return glaze_get<Traded>("traded", p);
    }


    // ============================================================
    // Open Interest
    // ============================================================

    Result<std::vector<OpenInterest>> open_interest(const std::string& condition_id) {
        QueryParams p;
        p.add("condition_id", condition_id);
        return glaze_get_array<OpenInterest>("oi", p);
    }

    // ============================================================
    // Live Volume
    // ============================================================

    Result<std::vector<LiveVolume>> live_volume(const std::string& event_id) {
        QueryParams p;
        p.add("id", event_id);
        return glaze_get_array<LiveVolume>("live-volume", p);
    }

    // ============================================================
    // Leaderboard
    // ============================================================

    Result<std::vector<LeaderboardEntry>> leaderboard(std::optional<int> limit = {},
                                                        std::optional<int> offset = {},
                                                        std::optional<std::string> user = {},
                                                        std::optional<std::string> time_period = {}) {
        QueryParams p;
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        if (user) p.add("user", *user);
        if (time_period) p.add("timePeriod", *time_period);
        return glaze_get_array<LeaderboardEntry>("v1/leaderboard", p);
    }

    // ============================================================
    // Builder endpoints
    // ============================================================

    Result<std::vector<BuilderLeaderboardEntry>> builder_leaderboard(
            std::optional<int> limit = {},
            std::optional<int> offset = {}) {
        QueryParams p;
        p.add_opt("limit", limit);
        p.add_opt("offset", offset);
        return glaze_get_array<BuilderLeaderboardEntry>("v1/builders/leaderboard", p);
    }

    Result<std::vector<BuilderVolumeEntry>> builder_volume(const std::string& builder,
                                                             std::optional<std::string> start = {},
                                                             std::optional<std::string> end = {}) {
        QueryParams p;
        p.add("builder", builder);
        if (start) p.add("start", *start);
        if (end)   p.add("end", *end);
        return glaze_get_array<BuilderVolumeEntry>("v1/builders/volume", p);
    }

private:
    template<typename T>
    Result<T> glaze_get(std::string_view path, const QueryParams& params = {}) {
        auto resp = http_.get(path, {}, params);
        if (!resp) return std::unexpected(resp.error());
        T result{};
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    template<typename T>
    Result<std::vector<T>> glaze_get_array(std::string_view path, const QueryParams& params = {}) {
        auto resp = http_.get(path, {}, params);
        if (!resp) return std::unexpected(resp.error());
        std::vector<T> result;
        auto ec = glz::read<glz::opts{.error_on_unknown_keys = false}>(result, *resp);
        if (ec) return std::unexpected(Error::internal("JSON parse: " + glz::format_error(ec, *resp)));
        return result;
    }

    HttpClient http_;
};

} // namespace polymarket
