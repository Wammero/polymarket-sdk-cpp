// Unit tests for order building: Decimal math, amounts, salt, struct hash, signing.
// Test vectors from Polymarket Rust SDK (tests/order.rs, src/clob/order_builder.rs).

#include <catch2/catch_test_macros.hpp>
#include <polymarket/order/order_builder.hpp>

using namespace polymarket;

static Signer test_signer() {
    return Signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
}

// === Decimal parsing ===

TEST_CASE("Decimal from_str integer", "[order][decimal]") {
    auto d = Decimal::from_str("123");
    REQUIRE(d.mantissa == 123);
    REQUIRE(d.scale == 0);
}

TEST_CASE("Decimal from_str with decimals", "[order][decimal]") {
    auto d = Decimal::from_str("0.56");
    REQUIRE(d.mantissa == 56);
    REQUIRE(d.scale == 2);
}

TEST_CASE("Decimal from_str zero", "[order][decimal]") {
    REQUIRE(Decimal::from_str("0").to_usdc() == 0);
    REQUIRE(Decimal::from_str("0.0").to_usdc() == 0);
    REQUIRE(Decimal::from_str("0.000000").to_usdc() == 0);
}

TEST_CASE("Decimal from_str one microUSDC", "[order][decimal]") {
    REQUIRE(Decimal::from_str("0.000001").to_usdc() == 1);
}

// === Decimal multiply + truncate (Rust SDK test vectors) ===

TEST_CASE("Buy tick=0.1: 0.5 * 21.04", "[order][amounts]") {
    auto product = (Decimal::from_str("21.04") * Decimal::from_str("0.5")).trunc(1 + 2);
    REQUIRE(product.to_usdc() == 10520000);
    REQUIRE(Decimal::from_str("21.04").to_usdc() == 21040000);
}

TEST_CASE("Buy tick=0.01: 0.56 * 21.04", "[order][amounts]") {
    auto product = (Decimal::from_str("21.04") * Decimal::from_str("0.56")).trunc(2 + 2);
    REQUIRE(product.to_usdc() == 11782400);
}

TEST_CASE("Buy tick=0.001: 0.056 * 21.04", "[order][amounts]") {
    auto product = (Decimal::from_str("21.04") * Decimal::from_str("0.056")).trunc(3 + 2);
    REQUIRE(product.to_usdc() == 1178240);
}

TEST_CASE("Buy tick=0.0001: 0.0056 * 21.04", "[order][amounts]") {
    auto product = (Decimal::from_str("21.04") * Decimal::from_str("0.0056")).trunc(4 + 2);
    REQUIRE(product.to_usdc() == 117824);
}

TEST_CASE("Buy 0.24 * 15", "[order][amounts]") {
    auto product = (Decimal::from_str("15") * Decimal::from_str("0.24")).trunc(4);
    REQUIRE(product.to_usdc() == 3600000);
}

TEST_CASE("Buy 0.82 * 101", "[order][amounts]") {
    auto product = (Decimal::from_str("101") * Decimal::from_str("0.82")).trunc(4);
    REQUIRE(product.to_usdc() == 82820000);
}

TEST_CASE("Buy 0.58 * 18233.33 (large)", "[order][amounts]") {
    auto product = (Decimal::from_str("18233.33") * Decimal::from_str("0.58")).trunc(4);
    REQUIRE(product.to_usdc() == 10575331400LL);
}

TEST_CASE("Sell 0.78 * 12.82", "[order][amounts]") {
    auto product = (Decimal::from_str("12.82") * Decimal::from_str("0.78")).trunc(4);
    REQUIRE(product.to_usdc() == 9999600);
}

TEST_CASE("Sell 0.39 * 2435.89", "[order][amounts]") {
    auto product = (Decimal::from_str("2435.89") * Decimal::from_str("0.39")).trunc(4);
    REQUIRE(product.to_usdc() == 949997100);
}

TEST_CASE("Sell 0.43 * 19.1", "[order][amounts]") {
    auto product = (Decimal::from_str("19.1") * Decimal::from_str("0.43")).trunc(4);
    REQUIRE(product.to_usdc() == 8213000);
}

// === Decimal trunc edge cases ===

TEST_CASE("Decimal trunc truncates not rounds", "[order][decimal]") {
    REQUIRE(Decimal::from_str("1.999999").trunc(2).mantissa == 199);
    REQUIRE(Decimal::from_str("0.999").trunc(0).mantissa == 0);
}

TEST_CASE("Decimal trunc scale up", "[order][decimal]") {
    REQUIRE(Decimal::from_str("1").trunc(6).mantissa == 1000000);
    REQUIRE(Decimal::from_str("1.5").trunc(6).mantissa == 1500000);
}

TEST_CASE("Decimal to_usdc large value", "[order][decimal]") {
    REQUIRE(Decimal::from_str("999999.999999").to_usdc() == 999999999999LL);
}

// === Salt generation ===

TEST_CASE("Salt is IEEE 754 safe", "[order][salt]") {
    for (int i = 0; i < 100; ++i) {
        auto s = generate_salt();
        REQUIRE(s <= ((1ULL << 53) - 1));
        REQUIRE(s > 0);
    }
}

TEST_CASE("Salt values vary", "[order][salt]") {
    auto s1 = generate_salt();
    auto s2 = generate_salt();
    // Extremely unlikely to be equal with good PRNG
    bool all_same = true;
    for (int i = 0; i < 10; ++i)
        if (generate_salt() != s1) all_same = false;
    REQUIRE_FALSE(all_same);
}

// === build_limit_order ===

TEST_CASE("Build buy order amounts", "[order][build]") {
    auto s = test_signer();
    auto o = build_limit_order(s, "12345", "0.50", "100.0", Side::Buy, "0.01", 10);
    REQUIRE(o.maker_amount == 50000000);   // 0.50 * 100 = 50 USDC = 50000000
    REQUIRE(o.taker_amount == 100000000);  // 100 shares = 100000000
    REQUIRE(o.side == 0);
    REQUIRE(o.fee_rate_bps == 10);
    REQUIRE(o.signature_type == 0);
}

TEST_CASE("Build sell order amounts", "[order][build]") {
    auto s = test_signer();
    auto o = build_limit_order(s, "12345", "0.55", "100.0", Side::Sell, "0.01", 0);
    REQUIRE(o.maker_amount == 100000000);  // 100 shares given
    REQUIRE(o.taker_amount == 55000000);   // 0.55 * 100 = 55 USDC received
    REQUIRE(o.side == 1);
}

TEST_CASE("Build order with all tick sizes", "[order][build]") {
    auto s = test_signer();
    // tick=0.1 → decimals=1, trunc_scale=3
    auto o1 = build_limit_order(s, "t", "0.5", "21.04", Side::Buy, "0.1", 0);
    REQUIRE(o1.maker_amount == 10520000);

    // tick=0.01 → decimals=2, trunc_scale=4
    auto o2 = build_limit_order(s, "t", "0.56", "21.04", Side::Buy, "0.01", 0);
    REQUIRE(o2.maker_amount == 11782400);

    // tick=0.001 → decimals=3, trunc_scale=5
    auto o3 = build_limit_order(s, "t", "0.056", "21.04", Side::Buy, "0.001", 0);
    REQUIRE(o3.maker_amount == 1178240);

    // tick=0.0001 → decimals=4, trunc_scale=6
    auto o4 = build_limit_order(s, "t", "0.0056", "21.04", Side::Buy, "0.0001", 0);
    REQUIRE(o4.maker_amount == 117824);
}

// === Order struct hash ===

TEST_CASE("Order struct hash is deterministic", "[order][hash]") {
    auto s = test_signer();
    Order o{};
    o.salt = 12345;
    o.maker = s.address();
    o.signer_addr = s.address();
    o.token_id = "71321045679252212594626385532706912750332728571942532289631379312455583992563";
    o.maker_amount = 50000000;
    o.taker_amount = 100000000;
    REQUIRE(order_struct_hash(o) == order_struct_hash(o));
}

TEST_CASE("Order struct hash changes with salt", "[order][hash]") {
    auto s = test_signer();
    Order o{};
    o.salt = 12345;
    o.maker = s.address();
    o.signer_addr = s.address();
    o.token_id = "12345";
    auto h1 = order_struct_hash(o);
    o.salt = 99999;
    REQUIRE(h1 != order_struct_hash(o));
}

// === sign_order ===

TEST_CASE("sign_order produces valid signature", "[order][sign]") {
    auto s = test_signer();
    Order o{};
    o.salt = 12345;
    o.maker = s.address();
    o.signer_addr = s.address();
    o.token_id = "71321045679252212594626385532706912750332728571942532289631379312455583992563";
    o.maker_amount = 50000000;
    o.taker_amount = 100000000;

    auto sig = sign_order(s, o, 137, false);
    REQUIRE(sig.starts_with("0x"));
    REQUIRE(sig.size() == 132);
}

TEST_CASE("sign_order neg_risk changes signature", "[order][sign]") {
    auto s = test_signer();
    Order o{};
    o.salt = 12345;
    o.maker = s.address();
    o.signer_addr = s.address();
    o.token_id = "12345";
    o.maker_amount = 50000000;
    o.taker_amount = 100000000;

    auto sig_normal = sign_order(s, o, 137, false);
    auto sig_neg = sign_order(s, o, 137, true);
    REQUIRE(sig_normal != sig_neg);
}

// === EIP-712 ===

TEST_CASE("EIP-712 domain separator deterministic", "[order][eip712]") {
    auto d1 = eip712_domain_separator("ClobAuthDomain", "1", 137);
    auto d2 = eip712_domain_separator("ClobAuthDomain", "1", 137);
    REQUIRE(d1 == d2);
}

TEST_CASE("EIP-712 different chain different domain", "[order][eip712]") {
    auto d1 = eip712_domain_separator("ClobAuthDomain", "1", 137);
    auto d2 = eip712_domain_separator("ClobAuthDomain", "1", 80002);
    REQUIRE(d1 != d2);
}

// === Decimal validation edge cases ===

TEST_CASE("Decimal::from_str rejects empty input", "[order][decimal]") {
    REQUIRE_THROWS_AS(Decimal::from_str(""), std::invalid_argument);
}

TEST_CASE("Decimal::from_str rejects non-numeric input", "[order][decimal]") {
    REQUIRE_THROWS_AS(Decimal::from_str("abc"), std::invalid_argument);
}

TEST_CASE("Decimal::from_str rejects partial number", "[order][decimal]") {
    REQUIRE_THROWS_AS(Decimal::from_str("12abc"), std::invalid_argument);
}

TEST_CASE("Decimal::from_str rejects negative values", "[order][decimal]") {
    REQUIRE_THROWS_AS(Decimal::from_str("-1.5"), std::invalid_argument);
}

TEST_CASE("Decimal::from_str rejects invalid fractional part", "[order][decimal]") {
    REQUIRE_THROWS_AS(Decimal::from_str("1.abc"), std::invalid_argument);
    REQUIRE_THROWS_AS(Decimal::from_str("1.x"), std::invalid_argument);
}

// === Decimal overflow ===

TEST_CASE("Decimal::operator* throws on int64 overflow", "[order][decimal]") {
    Decimal a{.mantissa = 1000000000000000000LL, .scale = 0};
    Decimal b{.mantissa = 10, .scale = 0};
    REQUIRE_THROWS_AS(a * b, std::overflow_error);
}

TEST_CASE("Decimal trunc throws on overflow", "[order][decimal]") {
    Decimal d{.mantissa = 1000000000000000000LL, .scale = 0};
    REQUIRE_THROWS_AS(d.trunc(6), std::overflow_error);
}

TEST_CASE("Decimal trunc large diff returns zero", "[order][decimal]") {
    Decimal d{.mantissa = 1, .scale = 20};
    auto r = d.trunc(0);
    REQUIRE(r.mantissa == 0);
    REQUIRE(r.scale == 0);
}

// === Negative amount validation ===

TEST_CASE("order_struct_hash rejects negative maker_amount", "[order][hash]") {
    Order o{};
    o.token_id = "12345";
    o.maker_amount = -1;
    o.taker_amount = 100;
    REQUIRE_THROWS_AS(order_struct_hash(o), std::invalid_argument);
}

TEST_CASE("order_struct_hash rejects negative taker_amount", "[order][hash]") {
    Order o{};
    o.token_id = "12345";
    o.maker_amount = 100;
    o.taker_amount = -50;
    REQUIRE_THROWS_AS(order_struct_hash(o), std::invalid_argument);
}

TEST_CASE("order_struct_hash accepts zero amounts", "[order][hash]") {
    Order o{};
    o.token_id = "12345";
    o.maker_amount = 0;
    o.taker_amount = 0;
    REQUIRE_NOTHROW(order_struct_hash(o));
}

TEST_CASE("order_struct_hash rejects non-digit token_id", "[order][hash]") {
    Order o{};
    o.token_id = "abc123";
    o.maker_amount = 100;
    o.taker_amount = 100;
    REQUIRE_THROWS_AS(order_struct_hash(o), std::invalid_argument);
}
