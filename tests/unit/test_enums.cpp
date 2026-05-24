// Unit tests for types/enums.hpp.
// Covers all to_string, from_string, tick_size helpers, round_config.

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <polymarket/types/enums.hpp>

using namespace polymarket;
using Catch::Approx;

// ============================================================
// to_string(Side)
// ============================================================

TEST_CASE("to_string Side::Buy", "[enums][side]") {
    REQUIRE(std::string_view(to_string(Side::Buy)) == "BUY");
}

TEST_CASE("to_string Side::Sell", "[enums][side]") {
    REQUIRE(std::string_view(to_string(Side::Sell)) == "SELL");
}

// ============================================================
// to_string(OrderType)
// ============================================================

TEST_CASE("to_string OrderType all variants", "[enums][order_type]") {
    REQUIRE(std::string_view(to_string(OrderType::GTC)) == "GTC");
    REQUIRE(std::string_view(to_string(OrderType::GTD)) == "GTD");
    REQUIRE(std::string_view(to_string(OrderType::FOK)) == "FOK");
    REQUIRE(std::string_view(to_string(OrderType::FAK)) == "FAK");
}

// ============================================================
// to_string(SignatureType)
// ============================================================

TEST_CASE("to_string SignatureType all variants", "[enums][sig_type]") {
    REQUIRE(std::string_view(to_string(SignatureType::EOA)) == "EOA");
    REQUIRE(std::string_view(to_string(SignatureType::PolyProxy)) == "POLY_PROXY");
    REQUIRE(std::string_view(to_string(SignatureType::PolyGnosisSafe)) == "POLY_GNOSIS_SAFE");
    REQUIRE(std::string_view(to_string(SignatureType::Poly1271)) == "POLY_1271");
}

TEST_CASE("SignatureType numeric values match on-chain enum", "[enums][sig_type][v2]") {
    REQUIRE(static_cast<uint8_t>(SignatureType::EOA)            == 0);
    REQUIRE(static_cast<uint8_t>(SignatureType::PolyProxy)      == 1);
    REQUIRE(static_cast<uint8_t>(SignatureType::PolyGnosisSafe) == 2);
    REQUIRE(static_cast<uint8_t>(SignatureType::Poly1271)       == 3);
}

// ============================================================
// to_string(AssetType)
// ============================================================

TEST_CASE("to_string AssetType Collateral", "[enums][asset_type]") {
    REQUIRE(std::string_view(to_string(AssetType::Collateral)) == "COLLATERAL");
}

TEST_CASE("to_string AssetType Conditional", "[enums][asset_type]") {
    REQUIRE(std::string_view(to_string(AssetType::Conditional)) == "CONDITIONAL");
}

// ============================================================
// to_string(OrderStatus)
// ============================================================

TEST_CASE("to_string OrderStatus all variants", "[enums][order_status]") {
    REQUIRE(std::string_view(to_string(OrderStatus::Live))      == "LIVE");
    REQUIRE(std::string_view(to_string(OrderStatus::Matched))   == "MATCHED");
    REQUIRE(std::string_view(to_string(OrderStatus::Canceled))  == "CANCELED");
    REQUIRE(std::string_view(to_string(OrderStatus::Delayed))   == "DELAYED");
    REQUIRE(std::string_view(to_string(OrderStatus::Unmatched)) == "UNMATCHED");
}

// ============================================================
// to_string(TradeStatus)
// ============================================================

TEST_CASE("to_string TradeStatus all variants", "[enums][trade_status]") {
    REQUIRE(std::string_view(to_string(TradeStatus::Matched))   == "MATCHED");
    REQUIRE(std::string_view(to_string(TradeStatus::Mined))     == "MINED");
    REQUIRE(std::string_view(to_string(TradeStatus::Confirmed)) == "CONFIRMED");
    REQUIRE(std::string_view(to_string(TradeStatus::Retrying))  == "RETRYING");
    REQUIRE(std::string_view(to_string(TradeStatus::Failed))    == "FAILED");
}

// ============================================================
// to_string(TraderSide)
// ============================================================

TEST_CASE("to_string TraderSide Taker", "[enums][trader_side]") {
    REQUIRE(std::string_view(to_string(TraderSide::Taker)) == "TAKER");
}

TEST_CASE("to_string TraderSide Maker", "[enums][trader_side]") {
    REQUIRE(std::string_view(to_string(TraderSide::Maker)) == "MAKER");
}

// ============================================================
// to_string(PriceHistoryInterval)
// ============================================================

TEST_CASE("to_string PriceHistoryInterval all variants", "[enums][interval]") {
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::OneMinute)) == "1m");
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::OneHour))   == "1h");
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::SixHours))  == "6h");
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::OneDay))    == "1d");
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::OneWeek))   == "1w");
    REQUIRE(std::string_view(to_string(PriceHistoryInterval::Max))       == "max");
}

// ============================================================
// side_from_string
// ============================================================

TEST_CASE("side_from_string BUY variants", "[enums][side]") {
    REQUIRE(side_from_string("BUY") == Side::Buy);
    REQUIRE(side_from_string("buy") == Side::Buy);
    REQUIRE(side_from_string("Buy") == Side::Buy);
}

TEST_CASE("side_from_string SELL variants", "[enums][side]") {
    REQUIRE(side_from_string("SELL") == Side::Sell);
    REQUIRE(side_from_string("sell") == Side::Sell);
    REQUIRE(side_from_string("Sell") == Side::Sell);
}

TEST_CASE("side_from_string invalid returns nullopt", "[enums][side]") {
    REQUIRE(!side_from_string("UNKNOWN").has_value());
    REQUIRE(!side_from_string("").has_value());
    REQUIRE(!side_from_string("bid").has_value());
}

// ============================================================
// order_type_from_string
// ============================================================

TEST_CASE("order_type_from_string all variants", "[enums][order_type]") {
    REQUIRE(order_type_from_string("GTC") == OrderType::GTC);
    REQUIRE(order_type_from_string("gtc") == OrderType::GTC);
    REQUIRE(order_type_from_string("GTD") == OrderType::GTD);
    REQUIRE(order_type_from_string("gtd") == OrderType::GTD);
    REQUIRE(order_type_from_string("FOK") == OrderType::FOK);
    REQUIRE(order_type_from_string("fok") == OrderType::FOK);
    REQUIRE(order_type_from_string("FAK") == OrderType::FAK);
    REQUIRE(order_type_from_string("fak") == OrderType::FAK);
}

TEST_CASE("order_type_from_string invalid returns nullopt", "[enums][order_type]") {
    REQUIRE(!order_type_from_string("IOC").has_value());
    REQUIRE(!order_type_from_string("").has_value());
}

// ============================================================
// order_status_from_string
// ============================================================

TEST_CASE("order_status_from_string all variants", "[enums][order_status]") {
    REQUIRE(order_status_from_string("LIVE")      == OrderStatus::Live);
    REQUIRE(order_status_from_string("live")      == OrderStatus::Live);
    REQUIRE(order_status_from_string("MATCHED")   == OrderStatus::Matched);
    REQUIRE(order_status_from_string("matched")   == OrderStatus::Matched);
    REQUIRE(order_status_from_string("CANCELED")  == OrderStatus::Canceled);
    REQUIRE(order_status_from_string("canceled")  == OrderStatus::Canceled);
    REQUIRE(order_status_from_string("DELAYED")   == OrderStatus::Delayed);
    REQUIRE(order_status_from_string("delayed")   == OrderStatus::Delayed);
    REQUIRE(order_status_from_string("UNMATCHED") == OrderStatus::Unmatched);
    REQUIRE(order_status_from_string("unmatched") == OrderStatus::Unmatched);
}

TEST_CASE("order_status_from_string invalid returns nullopt", "[enums][order_status]") {
    REQUIRE(!order_status_from_string("PENDING").has_value());
    REQUIRE(!order_status_from_string("").has_value());
}

// ============================================================
// trade_status_from_string
// ============================================================

TEST_CASE("trade_status_from_string all variants", "[enums][trade_status]") {
    REQUIRE(trade_status_from_string("MATCHED")   == TradeStatus::Matched);
    REQUIRE(trade_status_from_string("matched")   == TradeStatus::Matched);
    REQUIRE(trade_status_from_string("MINED")     == TradeStatus::Mined);
    REQUIRE(trade_status_from_string("mined")     == TradeStatus::Mined);
    REQUIRE(trade_status_from_string("CONFIRMED") == TradeStatus::Confirmed);
    REQUIRE(trade_status_from_string("confirmed") == TradeStatus::Confirmed);
    REQUIRE(trade_status_from_string("RETRYING")  == TradeStatus::Retrying);
    REQUIRE(trade_status_from_string("retrying")  == TradeStatus::Retrying);
    REQUIRE(trade_status_from_string("FAILED")    == TradeStatus::Failed);
    REQUIRE(trade_status_from_string("failed")    == TradeStatus::Failed);
}

TEST_CASE("trade_status_from_string invalid returns nullopt", "[enums][trade_status]") {
    REQUIRE(!trade_status_from_string("PENDING").has_value());
    REQUIRE(!trade_status_from_string("").has_value());
}

// ============================================================
// trader_side_from_string
// ============================================================

TEST_CASE("trader_side_from_string all variants", "[enums][trader_side]") {
    REQUIRE(trader_side_from_string("TAKER") == TraderSide::Taker);
    REQUIRE(trader_side_from_string("taker") == TraderSide::Taker);
    REQUIRE(trader_side_from_string("MAKER") == TraderSide::Maker);
    REQUIRE(trader_side_from_string("maker") == TraderSide::Maker);
}

TEST_CASE("trader_side_from_string invalid returns nullopt", "[enums][trader_side]") {
    REQUIRE(!trader_side_from_string("BUYER").has_value());
    REQUIRE(!trader_side_from_string("").has_value());
}

// ============================================================
// tick_size_value
// ============================================================

TEST_CASE("tick_size_value all variants", "[enums][tick_size]") {
    REQUIRE(tick_size_value(TickSize::Tenth)         == Approx(0.1));
    REQUIRE(tick_size_value(TickSize::Hundredth)     == Approx(0.01));
    REQUIRE(tick_size_value(TickSize::Thousandth)    == Approx(0.001));
    REQUIRE(tick_size_value(TickSize::TenThousandth) == Approx(0.0001));
}

// ============================================================
// tick_size_from_double
// ============================================================

TEST_CASE("tick_size_from_double all variants", "[enums][tick_size]") {
    REQUIRE(tick_size_from_double(0.1)    == TickSize::Tenth);
    REQUIRE(tick_size_from_double(0.01)   == TickSize::Hundredth);
    REQUIRE(tick_size_from_double(0.001)  == TickSize::Thousandth);
    REQUIRE(tick_size_from_double(0.0001) == TickSize::TenThousandth);
}

TEST_CASE("tick_size_from_double invalid returns nullopt", "[enums][tick_size]") {
    REQUIRE(!tick_size_from_double(0.5).has_value());
    REQUIRE(!tick_size_from_double(0.0).has_value());
    REQUIRE(!tick_size_from_double(0.05).has_value());
}

// ============================================================
// tick_size_from_string
// ============================================================

TEST_CASE("tick_size_from_string all variants", "[enums][tick_size]") {
    REQUIRE(tick_size_from_string("0.1")    == TickSize::Tenth);
    REQUIRE(tick_size_from_string("0.01")   == TickSize::Hundredth);
    REQUIRE(tick_size_from_string("0.001")  == TickSize::Thousandth);
    REQUIRE(tick_size_from_string("0.0001") == TickSize::TenThousandth);
}

TEST_CASE("tick_size_from_string invalid returns nullopt", "[enums][tick_size]") {
    REQUIRE(!tick_size_from_string("0.5").has_value());
    REQUIRE(!tick_size_from_string("").has_value());
    REQUIRE(!tick_size_from_string("0.2").has_value());
}

// ============================================================
// to_string out-of-range fallback returns (unreachable in practice)
// Hits the default return at the end of each switch statement.
// ============================================================

TEST_CASE("to_string OrderType out-of-range fallback", "[enums][order_type]") {
    REQUIRE(std::string_view(to_string(static_cast<OrderType>(99))) == "GTC");
}

TEST_CASE("to_string SignatureType out-of-range fallback", "[enums][sig_type]") {
    REQUIRE(std::string_view(to_string(static_cast<SignatureType>(99))) == "EOA");
}

TEST_CASE("to_string OrderStatus out-of-range fallback", "[enums][order_status]") {
    REQUIRE(std::string_view(to_string(static_cast<OrderStatus>(99))) == "LIVE");
}

TEST_CASE("to_string TradeStatus out-of-range fallback", "[enums][trade_status]") {
    REQUIRE(std::string_view(to_string(static_cast<TradeStatus>(99))) == "MATCHED");
}

TEST_CASE("to_string PriceHistoryInterval out-of-range fallback", "[enums][interval]") {
    REQUIRE(std::string_view(to_string(static_cast<PriceHistoryInterval>(99))) == "max");
}

TEST_CASE("tick_size_value out-of-range fallback", "[enums][tick_size]") {
    REQUIRE(tick_size_value(static_cast<TickSize>(99)) == Approx(0.01));
}

// ============================================================
// round_config
// ============================================================

TEST_CASE("round_config Tenth", "[enums][round_config]") {
    auto rc = round_config(TickSize::Tenth);
    REQUIRE(rc.price == 1);
    REQUIRE(rc.size == 2);
    REQUIRE(rc.amount == 3);
}

TEST_CASE("round_config Hundredth", "[enums][round_config]") {
    auto rc = round_config(TickSize::Hundredth);
    REQUIRE(rc.price == 2);
    REQUIRE(rc.size == 2);
    REQUIRE(rc.amount == 4);
}

TEST_CASE("round_config Thousandth", "[enums][round_config]") {
    auto rc = round_config(TickSize::Thousandth);
    REQUIRE(rc.price == 3);
    REQUIRE(rc.size == 2);
    REQUIRE(rc.amount == 5);
}

TEST_CASE("round_config TenThousandth", "[enums][round_config]") {
    auto rc = round_config(TickSize::TenThousandth);
    REQUIRE(rc.price == 4);
    REQUIRE(rc.size == 2);
    REQUIRE(rc.amount == 6);
}

TEST_CASE("round_config out-of-range fallback", "[enums][round_config]") {
    auto rc = round_config(static_cast<TickSize>(99));
    REQUIRE(rc.price == 2);
    REQUIRE(rc.size == 2);
    REQUIRE(rc.amount == 4);
}
