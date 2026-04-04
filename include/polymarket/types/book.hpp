#pragma once

#include <optional>
#include <string>
#include <vector>

namespace polymarket {

// Single price level in the orderbook
struct OrderBookLevel {
    std::string price;  // decimal as string from API
    std::string size;   // decimal as string from API
};

// GET /book response
struct OrderBookSummary {
    std::string                    market;            // condition_id hex
    std::string                    asset_id;          // token_id
    std::string                    timestamp;         // unix ms as string
    std::optional<std::string>     hash;
    std::vector<OrderBookLevel>    bids;
    std::vector<OrderBookLevel>    asks;
    std::string                    min_order_size;
    std::string                    tick_size;
    bool                           neg_risk = false;
    std::optional<std::string>     last_trade_price;
};

} // namespace polymarket
