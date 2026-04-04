#pragma once

#include <optional>
#include <string>
#include <vector>

namespace polymarket {

// ============================================================
// Data API types (data-api.polymarket.com)
// All fields use camelCase to match API JSON keys (Glaze auto-reflection).
// ============================================================

struct Position {
    std::string proxyWallet;
    std::string asset;
    std::string conditionId;
    double      size = 0;
    double      avgPrice = 0;
    double      initialValue = 0;
    double      currentValue = 0;
    double      cashPnl = 0;
    double      percentPnl = 0;
    double      totalBought = 0;
    double      realizedPnl = 0;
    double      percentRealizedPnl = 0;
    double      curPrice = 0;
    bool        redeemable = false;
    bool        mergeable = false;
    bool        negativeRisk = false;
    std::optional<std::string> title;
    std::optional<std::string> slug;
    std::optional<std::string> icon;
    std::optional<std::string> eventSlug;
    std::optional<std::string> eventId;
    std::optional<std::string> outcome;
    int         outcomeIndex = 0;
    std::optional<std::string> oppositeOutcome;
    std::optional<std::string> oppositeAsset;
    std::optional<std::string> endDate;
};

struct ClosedPosition {
    std::string proxyWallet;
    std::string asset;
    std::string conditionId;
    double      avgPrice = 0;
    double      totalBought = 0;
    double      realizedPnl = 0;
    double      curPrice = 0;
    int64_t     timestamp = 0;
    std::optional<std::string> title;
    std::optional<std::string> slug;
    std::optional<std::string> icon;
    std::optional<std::string> eventSlug;
    std::optional<std::string> outcome;
    int         outcomeIndex = 0;
    std::optional<std::string> oppositeOutcome;
    std::optional<std::string> oppositeAsset;
    std::optional<std::string> endDate;
};

struct DataTrade {
    std::string proxyWallet;
    std::string side;
    std::string asset;
    std::string conditionId;
    double      size = 0;
    double      price = 0;
    int64_t     timestamp = 0;
    std::optional<std::string> title;
    std::optional<std::string> slug;
    std::optional<std::string> icon;
    std::optional<std::string> eventSlug;
    std::optional<std::string> outcome;
    int         outcomeIndex = 0;
    std::optional<std::string> transactionHash;
    std::optional<std::string> name;
    std::optional<std::string> pseudonym;
    std::optional<std::string> profileImage;
};

struct Activity {
    std::string proxyWallet;
    int64_t     timestamp = 0;
    std::string type;
    double      size = 0;
    double      usdcSize = 0;
    std::optional<std::string> transactionHash;
    std::optional<double>      price;
    std::optional<std::string> asset;
    std::optional<std::string> side;
    std::optional<int>         outcomeIndex;
    std::optional<std::string> conditionId;
    std::optional<std::string> title;
    std::optional<std::string> slug;
    std::optional<std::string> icon;
    std::optional<std::string> eventSlug;
    std::optional<std::string> outcome;
};

struct Holder {
    std::string proxyWallet;
    std::string asset;
    double      amount = 0;
    int         outcomeIndex = 0;
    std::optional<std::string> name;
    std::optional<std::string> pseudonym;
    std::optional<std::string> bio;
    std::optional<std::string> profileImage;
    std::optional<bool>        displayUsernamePublic;
};

struct TokenHolders {
    std::string token;
    std::vector<Holder> holders;
};

struct LeaderboardEntry {
    std::string rank;
    std::string proxyWallet;
    std::optional<std::string> userName;
    double      vol = 0;
    double      pnl = 0;
    std::optional<std::string> profileImage;
    std::optional<std::string> xUsername;
    std::optional<bool>        verifiedBadge;
};

struct PortfolioValue {
    std::string user;
    double      value = 0;
};

struct Traded {
    std::string user;
    int         traded = 0;
};

struct OpenInterest {
    std::string market;
    double      value = 0;
};

struct MarketVolume {
    std::string market;
    double      value = 0;
};

struct LiveVolume {
    double                    total = 0;
    std::vector<MarketVolume> markets;
};

struct BuilderLeaderboardEntry {
    std::string rank;
    std::string builder;
    double      volume = 0;
    std::optional<std::string> name;
};

struct BuilderVolumeEntry {
    std::string date;
    double      volume = 0;
};

} // namespace polymarket
