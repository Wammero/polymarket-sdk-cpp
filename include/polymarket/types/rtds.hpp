#pragma once

// Real-Time Data Streaming (RTDS) types.
// Trade feed from wss://ws-live-data.polymarket.com

#include <cstdint>
#include <optional>
#include <string>

namespace polymarket {

// Trade payload from the RTDS activity/trades feed.
// Matches the Polymarket live data WebSocket protocol.
struct RtdsTrade {
    std::string asset;           // token ID
    std::string slug;            // market slug
    std::string title;           // market title (e.g. "Will BTC hit $100k?")
    std::string outcome;         // "Yes" or "No"
    double      price = 0;       // execution price (0.0–1.0)
    double      size = 0;        // number of shares
    std::string side;            // "BUY" or "SELL"
    std::string proxyWallet;     // trader's proxy wallet address
    std::string transactionHash; // Polygon transaction hash
    int64_t     timestamp = 0;   // unix timestamp
    std::optional<std::string> pseudonym;     // trader pseudonym (if set)
    std::optional<std::string> conditionId;   // market condition ID
    std::optional<std::string> eventSlug;     // parent event slug
};

// RTDS WebSocket envelope
struct RtdsEnvelope {
    std::string type;       // "trades", "price", etc.
    RtdsTrade   payload;
};

} // namespace polymarket
