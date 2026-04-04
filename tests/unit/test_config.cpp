// Unit tests for config.hpp: contract_config() and wallet_config().
// Covers all chain/neg_risk combinations including Amoy and unknown chains.

#include <catch2/catch_test_macros.hpp>
#include <polymarket/config.hpp>

using namespace polymarket;

// ============================================================
// contract_config — Polygon
// ============================================================

TEST_CASE("contract_config Polygon normal", "[config]") {
    auto c = contract_config(ChainId::Polygon, false);
    REQUIRE(std::string_view(c.exchange)    == POLYGON_EXCHANGE);
    REQUIRE(std::string_view(c.collateral)  == POLYGON_USDC);
    REQUIRE(!c.neg_risk_adapter.has_value());
}

TEST_CASE("contract_config Polygon neg_risk", "[config]") {
    auto c = contract_config(ChainId::Polygon, true);
    REQUIRE(std::string_view(c.exchange)    == POLYGON_NEG_RISK_EXCHANGE);
    REQUIRE(std::string_view(c.collateral)  == POLYGON_USDC);
    REQUIRE(c.neg_risk_adapter.has_value());
    REQUIRE(std::string_view(*c.neg_risk_adapter) == POLYGON_NEG_RISK_ADAPTER);
}

// ============================================================
// contract_config — Amoy testnet
// ============================================================

TEST_CASE("contract_config Amoy normal", "[config]") {
    auto c = contract_config(ChainId::Amoy, false);
    REQUIRE(std::string_view(c.exchange)   == AMOY_EXCHANGE);
    REQUIRE(std::string_view(c.collateral) == AMOY_USDC);
    REQUIRE(!c.neg_risk_adapter.has_value());
}

TEST_CASE("contract_config Amoy neg_risk", "[config]") {
    // Amoy has no neg-risk adapter — adapter should be nullopt
    auto c = contract_config(ChainId::Amoy, true);
    REQUIRE(std::string_view(c.exchange)   == AMOY_NEG_RISK_EXCHANGE);
    REQUIRE(std::string_view(c.collateral) == AMOY_USDC);
    REQUIRE(!c.neg_risk_adapter.has_value());
}

// ============================================================
// contract_config — unknown chain
// ============================================================

TEST_CASE("contract_config unknown chain returns empty", "[config]") {
    auto c = contract_config(static_cast<ChainId>(9999), false);
    REQUIRE(c.exchange.empty());
    REQUIRE(c.collateral.empty());
    REQUIRE(!c.neg_risk_adapter.has_value());
}

// ============================================================
// wallet_config
// ============================================================

TEST_CASE("wallet_config Polygon has proxy factory", "[config]") {
    auto w = wallet_config(ChainId::Polygon);
    REQUIRE(w.proxy_factory.has_value());
    REQUIRE(std::string_view(*w.proxy_factory) == POLYGON_PROXY_FACTORY);
    REQUIRE(std::string_view(w.safe_factory)   == POLYGON_SAFE_FACTORY);
}

TEST_CASE("wallet_config Amoy has no proxy factory", "[config]") {
    auto w = wallet_config(ChainId::Amoy);
    REQUIRE(!w.proxy_factory.has_value());
    REQUIRE(std::string_view(w.safe_factory) == AMOY_SAFE_FACTORY);
}

TEST_CASE("wallet_config unknown chain returns empty", "[config]") {
    auto w = wallet_config(static_cast<ChainId>(9999));
    REQUIRE(!w.proxy_factory.has_value());
    REQUIRE(w.safe_factory.empty());
}
