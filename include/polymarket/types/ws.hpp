#pragma once

#include <polymarket/types/book.hpp>
#include <glaze/glaze.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace polymarket {

// ============================================================
// WebSocket message types (Polymarket CLOB WS)
//
// All fields use std::string — safe to store beyond callback scope.
// Glaze parses with direct dispatch (no tagged variant overhead).
// ============================================================

// --- Market channel events ---

struct WsBookUpdate {
    std::string                  event_type;
    std::string                  asset_id;
    std::string                  market;
    std::string                  timestamp;
    std::vector<OrderBookLevel>  bids;
    std::vector<OrderBookLevel>  asks;
    std::string                  hash;
};

struct WsPriceChangeBatch {
    std::string              asset_id;
    std::string              price;
    std::string              size;
    std::string              side;
    std::optional<std::string> hash;
    std::optional<std::string> best_bid;
    std::optional<std::string> best_ask;
};

struct WsPriceChange {
    std::string                     event_type;
    std::string                     market;
    std::string                     timestamp;
    std::vector<WsPriceChangeBatch> price_changes;
};

struct WsLastTradePrice {
    std::string                event_type;
    std::string                asset_id;
    std::string                market;
    std::string                price;
    std::optional<std::string> side;
    std::optional<std::string> size;
    std::optional<std::string> fee_rate_bps;
    std::string                timestamp;
    std::optional<std::string> transaction_hash;
};

struct WsTickSizeChange {
    std::string event_type;
    std::string asset_id;
    std::string market;
    std::string old_tick_size;
    std::string new_tick_size;
    std::string timestamp;
};

struct WsBestBidAsk {
    std::string event_type;
    std::string asset_id;
    std::string market;
    std::string best_bid;
    std::string best_ask;
    std::string spread;
    std::string timestamp;
};

struct WsEventMessage {
    std::string id;
    std::string ticker;
    std::string slug;
    std::string title;
    std::string description;
};

struct WsNewMarket {
    std::string                   event_type;
    std::string                   id;
    std::string                   question;
    std::string                   market;
    std::string                   slug;
    std::string                   description;
    std::vector<std::string>      assets_ids;
    std::vector<std::string>      outcomes;
    std::optional<WsEventMessage> event_message;
    std::string                   timestamp;
};

struct WsMarketResolved {
    std::string                   event_type;
    std::string                   id;
    std::string                   market;
    std::vector<std::string>      assets_ids;
    std::string                   winning_asset_id;
    std::string                   winning_outcome;
    std::optional<WsEventMessage> event_message;
    std::string                   timestamp;
};

// --- User channel events ---

struct WsOrderMaker {
    std::string asset_id;
    std::string matched_amount;
    std::string order_id;
    std::string outcome;
    std::string owner;
    std::string price;
};

struct WsTradeMessage {
    std::string                event_type;
    std::string                id;
    std::string                market;
    std::string                asset_id;
    std::string                side;
    std::string                size;
    std::string                price;
    std::string                status;
    std::optional<std::string> msg_type;
    std::optional<std::string> outcome;
    std::optional<std::string> owner;
    std::optional<std::string> trade_owner;
    std::optional<std::string> taker_order_id;
    std::optional<std::string> fee_rate_bps;
    std::optional<std::string> transaction_hash;
    std::optional<std::string> trader_side;
    std::vector<WsOrderMaker>  maker_orders;
    std::optional<int64_t>     timestamp;
    std::optional<int64_t>     last_update;
    std::optional<int64_t>     matchtime;
};

struct WsOrderMessage {
    std::string                event_type;
    std::string                id;
    std::string                market;
    std::string                asset_id;
    std::string                side;
    std::string                price;
    std::optional<std::string> outcome;
    std::optional<std::string> owner;
    std::optional<std::string> original_size;
    std::optional<std::string> size_matched;
    std::optional<std::string> status;
    std::optional<std::string> msg_type;
    std::optional<int64_t>     timestamp;
    std::optional<std::vector<std::string>> associate_trades;
};

// Safe to store, move, queue. All fields own their data.
using WsMessage = std::variant<
    WsBookUpdate,
    WsPriceChange,
    WsLastTradePrice,
    WsTickSizeChange,
    WsBestBidAsk,
    WsNewMarket,
    WsMarketResolved,
    WsTradeMessage,
    WsOrderMessage
>;

} // namespace polymarket

// Glaze tagged variant (used only for array parsing fallback)
template<>
struct glz::meta<polymarket::WsMessage> {
    static constexpr std::string_view tag = "event_type";
    static constexpr auto ids = std::array{
        "book", "price_change", "last_trade_price",
        "tick_size_change", "best_bid_ask", "new_market",
        "market_resolved", "trade", "order"
    };
};
