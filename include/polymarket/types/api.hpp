#pragma once

#include <polymarket/core/small_vector.hpp>
#include <polymarket/types/aliases.hpp>
#include <polymarket/types/enums.hpp>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace polymarket {

// API key credentials (L2 auth)
// Rust: Credentials { key: ApiKey(Uuid), secret: SecretString, passphrase: SecretString }
struct ApiCredentials {
    std::string key;         // UUID
    std::string secret;      // base64
    std::string passphrase;
};

// POST /order response (field names match API JSON: camelCase)
struct PostOrderResponse {
    bool                         success = false;
    std::string                  errorMsg;
    std::string                  orderID;
    std::string                  status;          // "live", "matched", "delayed", etc.
    std::string                  makingAmount;
    std::string                  takingAmount;
    std::vector<std::string>     transactionHashes;
    std::vector<std::string>     tradeIds;
};

// DELETE /orders response
// Rust: #[serde(rename_all = "camelCase")]
struct CancelOrdersResponse {
    std::vector<std::string>                       canceled;
    std::unordered_map<std::string, std::string>   not_canceled;  // order_id -> reason
};

// GET /balance-allowance response
struct BalanceAllowanceResponse {
    std::string                                    balance;      // Rust: Decimal
    std::unordered_map<std::string, std::string>   allowances;   // Rust: HashMap<Address, String>
};

// GET /tick-size response
// Rust: minimum_tick_size: TickSize (deserialized from Decimal)
struct TickSizeResponse {
    double minimum_tick_size;
};

// GET /neg-risk response
struct NegRiskResponse {
    bool neg_risk;
};

// GET /fee-rate response
// Rust: base_fee: u32
struct FeeRateResponse {
    int base_fee;
};

// GET /midpoint response
// Rust: mid: Decimal
struct MidpointResponse {
    std::string mid;
};

// GET /price response
// Rust: price: Decimal
struct PriceResponse {
    std::string price;
};

// GET /spread response
// Rust: spread: Decimal
struct SpreadResponse {
    std::string spread;
};

// GET /last-trade-price response
// Rust: price: Decimal, side: Side
struct LastTradePriceResponse {
    std::string price;
    Side        side;
};

// GET /order-scoring response
struct OrderScoringResponse {
    bool scoring;
};

// Rust: BanStatusResponse
struct BanStatusResponse {
    bool closed_only;
};

// Notification from GET /notifications
// Rust: type: u32, owner: ApiKey, payload: NotificationPayload (full struct)
struct NotificationPayload {
    std::string asset_id;
    HexHash     condition_id;
    std::string event_slug;
    std::string icon;
    std::string image;
    HexHash     market;
    std::string market_slug;
    std::string matched_size;
    std::string order_id;
    std::string original_size;
    std::string outcome;
    int         outcome_index;
    std::string owner;
    std::string price;
    std::string question;
    std::string remaining_size;
    std::string series_slug;
    Side        side;
    std::string trade_id;
    HexHash     transaction_hash;
    OrderType   order_type;
};

struct Notification {
    int                 type;
    std::string         owner;     // Rust: ApiKey (Uuid)
    NotificationPayload payload;
};

// Cursor-based pagination wrapper
// Rust: Page<T> { data: Vec<T>, next_cursor: String, limit: u64, count: u64 }
template<typename T>
struct Page {
    std::vector<T> data;
    std::string    next_cursor;
    uint64_t       limit;
    uint64_t       count;
};

// Heartbeat response
// Rust: heartbeat_id: Uuid, error: Option<String>
struct HeartbeatResponse {
    std::string                heartbeat_id;
    std::optional<std::string> error;
};

// GET /data/orders response
struct OpenOrderResponse {
    std::string id;
    std::string status;
    std::string owner;
    std::string market;
    std::string asset_id;
    std::string side;
    std::string original_size;
    std::string size_matched;
    std::string price;
    std::string outcome;
    std::string order_type;
    int64_t     created_at = 0;
    std::string expiration;
    std::vector<std::string> associate_trades;
};

// GET /data/trades response (CLOB authenticated)
struct TradeResponseClob {
    std::string id;
    std::string taker_order_id;
    std::string market;
    std::string asset_id;
    std::string side;
    std::string size;
    std::string fee_rate_bps;
    std::string price;
    std::string status;
    std::string match_time;
    std::string last_update;
    std::string outcome;
    std::string owner;
    std::string maker_address;
    std::string transaction_hash;
    std::string trader_side;
    std::optional<std::string> error_msg;
};

} // namespace polymarket
