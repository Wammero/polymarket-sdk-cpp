#pragma once

#include <polymarket/core/fixed_str.hpp>
#include <polymarket/types/enums.hpp>
#include <cstdint>
#include <optional>
#include <string_view>

namespace polymarket {

// --- USDC constants ---
inline constexpr uint32_t USDC_DECIMALS   = 6;
inline constexpr uint32_t LOT_SIZE_SCALE  = 2;  // max decimal places for size

// --- EIP-712 protocol constants ---
inline constexpr std::string_view ORDER_PROTOCOL_NAME    = "Polymarket CTF Exchange";
inline constexpr std::string_view ORDER_PROTOCOL_VERSION = "1";
inline constexpr std::string_view AUTH_DOMAIN_NAME       = "ClobAuthDomain";
inline constexpr std::string_view AUTH_DOMAIN_VERSION    = "1";
inline constexpr std::string_view AUTH_MESSAGE =
    "This message attests that I control the given wallet";

// --- Contract addresses per chain ---
// Matches Rust SDK's phf::phf_map! CONFIG / NEG_RISK_CONFIG / WALLET_CONFIG

struct ContractConfig {
    Address exchange;
    Address collateral;
    Address conditional_tokens;
    std::optional<Address> neg_risk_adapter;
};

struct WalletConfig {
    std::optional<Address> proxy_factory;
    Address safe_factory;
};

// --- Polygon Mainnet (137) ---

inline constexpr auto POLYGON_EXCHANGE          = "0x4bFb41d5B3570DeFd03C39a9A4D8dE6Bd8B8982E";
inline constexpr auto POLYGON_NEG_RISK_EXCHANGE = "0xC5d563A36AE78145C45a50134d48A1215220f80a";
inline constexpr auto POLYGON_NEG_RISK_ADAPTER  = "0xd91E80cF2E7be2e162c6513ceD06f1dD0dA35296";
inline constexpr auto POLYGON_CONDITIONAL       = "0x4D97DCd97eC945f40cF65F87097ACe5EA0476045";
inline constexpr auto POLYGON_USDC              = "0x2791Bca1f2de4661ED88A30C99A7a9449Aa84174";
inline constexpr auto POLYGON_PROXY_FACTORY     = "0xaB45c5A4B0c941a2F231C04C3f49182e1A254052";
inline constexpr auto POLYGON_SAFE_FACTORY      = "0xaacFeEa03eb1561C4e67d661e40682Bd20E3541b";

// --- Amoy Testnet (80002) ---

inline constexpr auto AMOY_EXCHANGE             = "0xdFE02Eb6733538f8Ea35D585af8DE5958AD99E40";
inline constexpr auto AMOY_NEG_RISK_EXCHANGE    = "0xd91E80cF2E7be2e162c6513ceD06f1dD0dA35296";
inline constexpr auto AMOY_CONDITIONAL          = "0x69308FB512518e39F9b16112fA8d994F4e2Bf8bB";
inline constexpr auto AMOY_USDC                 = "0x9c4e1703476e875070ee25b56a58b008cfb8fa78";
inline constexpr auto AMOY_SAFE_FACTORY         = "0xaacFeEa03eb1561C4e67d661e40682Bd20E3541b";

// --- API URLs (defaults, same as Rust SDK) ---

inline constexpr std::string_view CLOB_API_URL  = "https://clob.polymarket.com";
inline constexpr std::string_view GAMMA_API_URL  = "https://gamma-api.polymarket.com";
inline constexpr std::string_view DATA_API_URL   = "https://data-api.polymarket.com";
inline constexpr std::string_view WS_MARKET_URL  = "wss://ws-subscriptions-clob.polymarket.com/ws/market";
inline constexpr std::string_view WS_USER_URL    = "wss://ws-subscriptions-clob.polymarket.com/ws/user";
inline constexpr std::string_view GEOBLOCK_URL   = "https://polymarket.com";

// --- Config lookup by chain ID + neg_risk (mirrors Rust's contract_config()) ---

inline ContractConfig contract_config(ChainId chain, bool neg_risk) {
    if (chain == ChainId::Polygon) {
        if (neg_risk) {
            return {
                Address(POLYGON_NEG_RISK_EXCHANGE),
                Address(POLYGON_USDC),
                Address(POLYGON_CONDITIONAL),
                Address(POLYGON_NEG_RISK_ADAPTER),
            };
        }
        return {
            Address(POLYGON_EXCHANGE),
            Address(POLYGON_USDC),
            Address(POLYGON_CONDITIONAL),
            std::nullopt,
        };
    }
    if (chain == ChainId::Amoy) {
        if (neg_risk) {
            return {
                Address(AMOY_NEG_RISK_EXCHANGE),
                Address(AMOY_USDC),
                Address(AMOY_CONDITIONAL),
                std::nullopt, // neg-risk adapter not deployed on Amoy testnet
            };
        }
        return {
            Address(AMOY_EXCHANGE),
            Address(AMOY_USDC),
            Address(AMOY_CONDITIONAL),
            std::nullopt,
        };
    }
    // Unknown chain — return empty (caller should handle)
    return {{}, {}, {}, std::nullopt};
}

inline WalletConfig wallet_config(ChainId chain) {
    if (chain == ChainId::Polygon) {
        return {Address(POLYGON_PROXY_FACTORY), Address(POLYGON_SAFE_FACTORY)};
    }
    if (chain == ChainId::Amoy) {
        return {std::nullopt, Address(AMOY_SAFE_FACTORY)};
    }
    return {std::nullopt, {}};
}

} // namespace polymarket
