#pragma once

#include <charconv>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace polymarket {

// Lightweight query parameter builder.
// Accumulates key=value pairs, serializes to ?key1=val1&key2=val2
// URL-encoding is done at serialization time via curl_easy_escape.
class QueryParams {
public:
    QueryParams() = default;

    QueryParams& add(std::string key, std::string value) {
        params_.emplace_back(std::move(key), std::move(value));
        return *this;
    }

    // Convenience: add only if value is non-empty
    QueryParams& add_if(std::string key, std::string_view value) {
        if (!value.empty())
            params_.emplace_back(std::move(key), std::string(value));
        return *this;
    }

    // Convenience: add optional
    template<typename T>
    QueryParams& add_opt(std::string key, const std::optional<T>& value) {
        if (value.has_value()) {
            if constexpr (std::is_same_v<T, std::string>)
                params_.emplace_back(std::move(key), *value);
            else if constexpr (std::is_same_v<T, bool>)
                params_.emplace_back(std::move(key), *value ? "true" : "false");
            else if constexpr (std::is_floating_point_v<T>) {
                char buf[32];
                auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf),
                                               static_cast<double>(*value),
                                               std::chars_format::general);
                if (ec == std::errc{})
                    params_.emplace_back(std::move(key), std::string(buf, ptr));
            } else
                params_.emplace_back(std::move(key), std::to_string(*value));
        }
        return *this;
    }

    bool empty() const noexcept { return params_.empty(); }
    std::size_t size() const noexcept { return params_.size(); }

    // Raw access for curl_easy_escape encoding
    const std::vector<std::pair<std::string, std::string>>& pairs() const noexcept {
        return params_;
    }

    // Serialize without URL-encoding (for pre-validated values like token_ids, cursors).
    // Returns "" if empty, otherwise "?key1=val1&key2=val2"
    std::string to_string_raw() const {
        if (params_.empty()) return {};
        std::string result;
        result.reserve(128);
        result += '?';
        for (std::size_t i = 0; i < params_.size(); ++i) {
            if (i > 0) result += '&';
            result += params_[i].first;
            result += '=';
            result += params_[i].second;
        }
        return result;
    }

private:
    std::vector<std::pair<std::string, std::string>> params_;
};

} // namespace polymarket
