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

// ============================================================
// V2 — contract_config_v2 (pUSD collateral, new exchange addresses)
// ============================================================

TEST_CASE("contract_config_v2 Polygon normal returns V2 exchange", "[config][v2]") {
    auto c = contract_config_v2(ChainId::Polygon, false);
    REQUIRE(std::string_view(c.exchange)   == POLYGON_EXCHANGE_V2);
    REQUIRE(std::string_view(c.collateral) == POLYGON_PUSD);
    REQUIRE(std::string_view(c.conditional_tokens) == POLYGON_CONDITIONAL);
    REQUIRE(!c.neg_risk_adapter.has_value());
}

TEST_CASE("contract_config_v2 Polygon neg_risk returns V2 neg-risk exchange", "[config][v2]") {
    auto c = contract_config_v2(ChainId::Polygon, true);
    REQUIRE(std::string_view(c.exchange)   == POLYGON_NEG_RISK_EXCHANGE_V2);
    REQUIRE(std::string_view(c.collateral) == POLYGON_PUSD);
    REQUIRE(c.neg_risk_adapter.has_value());
    REQUIRE(std::string_view(*c.neg_risk_adapter) == POLYGON_NEG_RISK_ADAPTER);
}

TEST_CASE("contract_config_v2 Amoy uses V2 addresses", "[config][v2]") {
    auto c = contract_config_v2(ChainId::Amoy, false);
    REQUIRE(std::string_view(c.exchange) == AMOY_EXCHANGE_V2);
    REQUIRE(std::string_view(c.exchange) == POLYGON_EXCHANGE_V2); // V2 same addr on both chains
    REQUIRE(!c.neg_risk_adapter.has_value());
}

TEST_CASE("contract_config_v2 Amoy collateral matches Polygon V2 collateral", "[config][v2]") {
    auto amoy    = contract_config_v2(ChainId::Amoy, false);
    auto polygon = contract_config_v2(ChainId::Polygon, false);
    REQUIRE(std::string_view(amoy.collateral) == std::string_view(polygon.collateral));
    REQUIRE(std::string_view(amoy.collateral) == POLYGON_PUSD);
    REQUIRE(std::string_view(amoy.collateral) != AMOY_USDC);
}

TEST_CASE("contract_config_v2 Amoy neg_risk", "[config][v2]") {
    auto c = contract_config_v2(ChainId::Amoy, true);
    REQUIRE(std::string_view(c.exchange) == AMOY_NEG_RISK_EXCHANGE_V2);
    REQUIRE(std::string_view(c.exchange) == POLYGON_NEG_RISK_EXCHANGE_V2);
}

TEST_CASE("contract_config_v2 unknown chain returns empty", "[config][v2]") {
    auto c = contract_config_v2(static_cast<ChainId>(9999), false);
    REQUIRE(c.exchange.empty());
}

TEST_CASE("V2 exchange address differs from V1 exchange address", "[config][v2]") {
    auto v1 = contract_config(ChainId::Polygon, false);
    auto v2 = contract_config_v2(ChainId::Polygon, false);
    REQUIRE(std::string_view(v1.exchange) != std::string_view(v2.exchange));
    REQUIRE(std::string_view(v1.collateral) != std::string_view(v2.collateral)); // USDC.e vs pUSD
}

TEST_CASE("V2 neg-risk exchange differs from V1 neg-risk exchange", "[config][v2]") {
    auto v1 = contract_config(ChainId::Polygon, true);
    auto v2 = contract_config_v2(ChainId::Polygon, true);
    REQUIRE(std::string_view(v1.exchange) != std::string_view(v2.exchange));
}

// ============================================================
// V2 protocol constants & URLs
// ============================================================

TEST_CASE("ORDER_PROTOCOL_VERSION_V2 is the string \"2\"", "[config][v2]") {
    REQUIRE(ORDER_PROTOCOL_VERSION_V2 == "2");
    REQUIRE(ORDER_PROTOCOL_VERSION    == "1");
}

TEST_CASE("CLOB_V2_API_URL points to clob-v2 host", "[config][v2]") {
    REQUIRE(CLOB_V2_API_URL == "https://clob-v2.polymarket.com");
    REQUIRE(CLOB_API_URL    == "https://clob.polymarket.com");
    REQUIRE(CLOB_V2_API_URL != CLOB_API_URL);
}

TEST_CASE("V2 exchange addresses are 0xE111/0xe222 prefixed", "[config][v2]") {
    using sv = std::string_view;
    REQUIRE(sv(POLYGON_EXCHANGE_V2).starts_with("0xE111"));
    REQUIRE(sv(POLYGON_NEG_RISK_EXCHANGE_V2).starts_with("0xe222"));
}

TEST_CASE("ORDER_PROTOCOL_NAME unchanged between V1 and V2", "[config][v2]") {
    // Domain name stays "Polymarket CTF Exchange" — only the version bumps.
    REQUIRE(ORDER_PROTOCOL_NAME == "Polymarket CTF Exchange");
}
