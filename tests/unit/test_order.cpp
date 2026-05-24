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

// === V2 Order tests (pUSD exchange, EIP-712 domain version "2") ===

TEST_CASE("order_struct_hash_v2 deterministic", "[order][v2][hash]") {
    OrderV2 o{};
    o.salt = 12345;
    o.token_id = "71321045679252212594626385532706912750332728571942532289631379312455583992563";
    o.maker_amount = 1000000;
    o.taker_amount = 2000000;
    o.side = 0;
    o.signature_type = 0;
    o.timestamp = 1700000000;
    // metadata and builder default to zero-bytes32
    auto h1 = order_struct_hash_v2(o);
    auto h2 = order_struct_hash_v2(o);
    REQUIRE(h1 == h2);
}

TEST_CASE("order_struct_hash_v2 changes with timestamp", "[order][v2][hash]") {
    OrderV2 a{}, b{};
    a.token_id = b.token_id = "1";
    a.timestamp = 1000; b.timestamp = 1001;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 changes with metadata", "[order][v2][hash]") {
    OrderV2 a{}, b{};
    a.token_id = b.token_id = "1";
    b.metadata[31] = 0x01;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 changes with builder", "[order][v2][hash]") {
    OrderV2 a{}, b{};
    a.token_id = b.token_id = "1";
    b.builder[0] = 0xFF;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 rejects negative amounts", "[order][v2][hash]") {
    OrderV2 o{};
    o.token_id = "1";
    o.maker_amount = -1;
    REQUIRE_THROWS_AS(order_struct_hash_v2(o), std::invalid_argument);
}

TEST_CASE("sign_order_v2 differs from sign_order v1", "[order][v2][sign]") {
    // Same logical order signed with V1 vs V2 hashing must produce different
    // signatures (different domain version, different struct shape).
    auto s = test_signer();
    Order v1{};
    v1.salt = 1;
    v1.maker = v1.signer_addr = s.address();
    v1.token_id = "1";
    v1.maker_amount = 1000;
    v1.taker_amount = 2000;
    v1.side = 0; v1.signature_type = 0;

    OrderV2 v2{};
    v2.salt = 1;
    v2.maker = v2.signer_addr = s.address();
    v2.token_id = "1";
    v2.maker_amount = 1000;
    v2.taker_amount = 2000;
    v2.side = 0; v2.signature_type = 0;
    v2.timestamp = 1700000000;

    auto sig_v1 = sign_order(s, v1, 137, false);
    auto sig_v2 = sign_order_v2(s, v2, 137, false);
    REQUIRE(sig_v1 != sig_v2);
}

TEST_CASE("sign_order_v2 deterministic", "[order][v2][sign]") {
    auto s = test_signer();
    OrderV2 o{};
    o.salt = 42;
    o.maker = o.signer_addr = s.address();
    o.token_id = "1";
    o.maker_amount = 1000;
    o.taker_amount = 2000;
    o.timestamp = 1700000000;
    REQUIRE(sign_order_v2(s, o, 137, false) == sign_order_v2(s, o, 137, false));
}

TEST_CASE("SignatureType::Poly1271 to_string", "[order][v2][enum]") {
    REQUIRE(std::string_view(to_string(SignatureType::Poly1271)) == "POLY_1271");
}

TEST_CASE("contract_config_v2 returns V2 exchange address", "[order][v2][config]") {
    auto cfg = contract_config_v2(ChainId::Polygon, false);
    REQUIRE(cfg.exchange == Address(POLYGON_EXCHANGE_V2));
    REQUIRE(cfg.collateral == Address(POLYGON_PUSD));
}

TEST_CASE("contract_config_v2 neg_risk uses V2 neg-risk exchange", "[order][v2][config]") {
    auto cfg = contract_config_v2(ChainId::Polygon, true);
    REQUIRE(cfg.exchange == Address(POLYGON_NEG_RISK_EXCHANGE_V2));
}

// === V2 EIP-712 type-hash assertion ===

TEST_CASE("V2 order type-hash matches EIP-712 spec", "[order][v2][hash][typehash]") {
    // Hash of the canonical V2 type string. If this assertion ever fails,
    // either the type string drifted or keccak256 is broken — both block all
    // V2 trading because the on-chain exchange computes the same hash.
    auto type_hash = keccak256(
        "Order(uint256 salt,address maker,address signer,uint256 tokenId,"
        "uint256 makerAmount,uint256 takerAmount,uint8 side,uint8 signatureType,"
        "uint256 timestamp,bytes32 metadata,bytes32 builder)");

    constexpr std::array<uint8_t, 32> expected = {
        0xbb, 0x86, 0x31, 0x8a, 0x21, 0x38, 0xf5, 0xfa,
        0x8a, 0xe3, 0x2f, 0xbe, 0x8e, 0x65, 0x9f, 0x8f,
        0xcf, 0x13, 0xcc, 0x6a, 0xe4, 0x01, 0x4a, 0x70,
        0x78, 0x93, 0x05, 0x54, 0x33, 0x81, 0x85, 0x89,
    };
    for (size_t i = 0; i < 32; ++i) REQUIRE(type_hash[i] == expected[i]);
}

// === V2 hash regression snapshot ===

TEST_CASE("order_struct_hash_v2 fixed-input snapshot", "[order][v2][hash][snapshot]") {
    OrderV2 o{};
    o.salt = 12345;
    o.token_id = "1";
    o.maker_amount = 1000000;
    o.taker_amount = 500000;
    o.side = 0;
    o.signature_type = 0;
    o.timestamp = 1700000000;
    auto h = order_struct_hash_v2(o);
    REQUIRE(order_struct_hash_v2(o) == h);

    // Fixed snapshot — drift here means ABI encoding of OrderV2 fields changed.
    constexpr std::array<uint8_t, 32> expected = {
        0x85, 0x92, 0x72, 0x29, 0x8a, 0x54, 0xce, 0xfb,
        0xa9, 0x72, 0x22, 0x11, 0x41, 0xaf, 0xf7, 0xd3,
        0x09, 0x18, 0x08, 0x47, 0x66, 0xba, 0x7d, 0x98,
        0x7f, 0xdf, 0xee, 0x70, 0xbb, 0xef, 0x1c, 0xb3,
    };
    for (size_t i = 0; i < 32; ++i) REQUIRE(h[i] == expected[i]);

    o.side = 1;
    REQUIRE(order_struct_hash_v2(o) != h);
}

TEST_CASE("order_struct_hash_v2 changes with signature_type", "[order][v2][hash]") {
    OrderV2 a{}; a.token_id = "1"; a.signature_type = 0;
    OrderV2 b = a;                  b.signature_type = 3;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 changes with salt", "[order][v2][hash]") {
    OrderV2 a{}; a.token_id = "1"; a.salt = 1;
    OrderV2 b = a;                  b.salt = 2;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 changes with token_id", "[order][v2][hash]") {
    OrderV2 a{}; a.token_id = "1";
    OrderV2 b{}; b.token_id = "2";
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
}

TEST_CASE("order_struct_hash_v2 changes with maker/taker amounts", "[order][v2][hash]") {
    OrderV2 a{}; a.token_id = "1"; a.maker_amount = 100; a.taker_amount = 200;
    OrderV2 b = a;                  b.maker_amount = 999;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(b));
    OrderV2 c = a;                  c.taker_amount = 999;
    REQUIRE(order_struct_hash_v2(a) != order_struct_hash_v2(c));
}

TEST_CASE("order_struct_hash_v2 accepts maximum-length token_id", "[order][v2][hash]") {
    OrderV2 o{};
    o.token_id = "1" + std::string(76, '0');
    REQUIRE_NOTHROW(order_struct_hash_v2(o));
}

// === V2 wire-format JSON serialization (serialize_signed_order_v2) ===

#include <polymarket/clob/authenticated_client.hpp>

TEST_CASE("serialize_signed_order_v2 contains V2 fields and omits V1-only fields", "[order][v2][serialize]") {
    SignedOrderV2 s{};
    s.order.salt = 42;
    s.order.token_id = "12345";
    s.order.maker_amount = 1000;
    s.order.taker_amount = 2000;
    s.order.side = 0;
    s.order.signature_type = 2;
    s.order.timestamp = 1700000000;
    s.order.expiration = 1700001000;
    s.signature = "0xabcdef";
    s.order_type = OrderType::GTC;
    s.owner = "test-uuid";

    auto json = AuthenticatedClobClient::serialize_signed_order_v2(s);

    CHECK(json.find("\"salt\":42") != std::string::npos);
    CHECK(json.find("\"tokenId\":\"12345\"") != std::string::npos);
    CHECK(json.find("\"makerAmount\":\"1000\"") != std::string::npos);
    CHECK(json.find("\"takerAmount\":\"2000\"") != std::string::npos);
    CHECK(json.find("\"side\":\"BUY\"") != std::string::npos);
    CHECK(json.find("\"signatureType\":2") != std::string::npos);
    CHECK(json.find("\"timestamp\":\"1700000000\"") != std::string::npos);
    CHECK(json.find("\"expiration\":\"1700001000\"") != std::string::npos);
    CHECK(json.find("\"metadata\":\"0x0000000000000000000000000000000000000000000000000000000000000000\"") != std::string::npos);
    CHECK(json.find("\"builder\":\"0x0000000000000000000000000000000000000000000000000000000000000000\"") != std::string::npos);
    CHECK(json.find("\"signature\":\"0xabcdef\"") != std::string::npos);
    CHECK(json.find("\"orderType\":\"GTC\"") != std::string::npos);
    CHECK(json.find("\"owner\":\"test-uuid\"") != std::string::npos);
    CHECK(json.find("\"deferExec\":false") != std::string::npos);
    CHECK(json.find("\"postOnly\":false") != std::string::npos);

    CHECK(json.find("\"nonce\"") == std::string::npos);
    CHECK(json.find("\"feeRateBps\"") == std::string::npos);
}

TEST_CASE("serialize_signed_order_v2 emits post_only/defer_exec at top level", "[order][v2][serialize]") {
    SignedOrderV2 s{};
    s.order.token_id = "1";
    s.post_only  = true;
    s.defer_exec = true;
    auto json = AuthenticatedClobClient::serialize_signed_order_v2(s);
    CHECK(json.find("\"postOnly\":true")  != std::string::npos);
    CHECK(json.find("\"deferExec\":true") != std::string::npos);
    auto order_close = json.find("\"},\"owner\"");
    auto post_only_pos = json.find("\"postOnly\"");
    REQUIRE(order_close != std::string::npos);
    REQUIRE(post_only_pos != std::string::npos);
    REQUIRE(post_only_pos > order_close);
}

TEST_CASE("serialize_signed_order_v2 SELL side maps to string", "[order][v2][serialize]") {
    SignedOrderV2 s{};
    s.order.token_id = "1";
    s.order.side = 1;
    auto json = AuthenticatedClobClient::serialize_signed_order_v2(s);
    CHECK(json.find("\"side\":\"SELL\"") != std::string::npos);
}

TEST_CASE("serialize_signed_order_v2 emits non-zero metadata/builder as hex", "[order][v2][serialize]") {
    SignedOrderV2 s{};
    s.order.token_id = "1";
    s.order.metadata.fill(0xAB);
    s.order.builder[0] = 0xCD;
    auto json = AuthenticatedClobClient::serialize_signed_order_v2(s);
    CHECK(json.find("\"metadata\":\"0xabababababababababababababababababababababababababababababababab\"") != std::string::npos);
    // builder = 0xCD followed by 31 zero bytes
    CHECK(json.find("\"builder\":\"0xcd00000000000000000000000000000000000000000000000000000000000000\"") != std::string::npos);
}

TEST_CASE("serialize_signed_order_v2 orderType FOK/FAK/GTD round-trip", "[order][v2][serialize]") {
    SignedOrderV2 s{};
    s.order.token_id = "1";
    s.order_type = OrderType::FOK;
    CHECK(AuthenticatedClobClient::serialize_signed_order_v2(s).find("\"orderType\":\"FOK\"") != std::string::npos);
    s.order_type = OrderType::FAK;
    CHECK(AuthenticatedClobClient::serialize_signed_order_v2(s).find("\"orderType\":\"FAK\"") != std::string::npos);
    s.order_type = OrderType::GTD;
    CHECK(AuthenticatedClobClient::serialize_signed_order_v2(s).find("\"orderType\":\"GTD\"") != std::string::npos);
}

// === V2 build_limit_order_v2 ===

TEST_CASE("build_limit_order_v2 fills timestamp with current unix seconds", "[order][v2][build]") {
    auto s = test_signer();
    auto before = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    auto o = build_limit_order_v2(s, "1", "0.5", "10", Side::Buy, "0.01");
    auto after = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    REQUIRE(o.timestamp >= static_cast<uint64_t>(before));
    REQUIRE(o.timestamp <= static_cast<uint64_t>(after));
}

TEST_CASE("build_limit_order_v2 BUY computes maker/taker amounts", "[order][v2][build]") {
    auto s = test_signer();
    auto o = build_limit_order_v2(s, "1", "0.5", "10", Side::Buy, "0.01");
    REQUIRE(o.maker_amount == 5000000);
    REQUIRE(o.taker_amount == 10000000);
    REQUIRE(o.side == 0);
}

TEST_CASE("build_limit_order_v2 SELL computes maker/taker amounts", "[order][v2][build]") {
    auto s = test_signer();
    auto o = build_limit_order_v2(s, "1", "0.5", "10", Side::Sell, "0.01");
    REQUIRE(o.maker_amount == 10000000);
    REQUIRE(o.taker_amount == 5000000);
    REQUIRE(o.side == 1);
}

TEST_CASE("build_limit_order_v2 uses funder when provided", "[order][v2][build]") {
    auto s = test_signer();
    Address20 funder{};
    funder[0] = 0xCA; funder[19] = 0xFE;
    auto o = build_limit_order_v2(s, "1", "0.5", "10", Side::Buy, "0.01",
                                   SignatureType::PolyGnosisSafe, &funder);
    REQUIRE(o.maker == funder);
    REQUIRE(o.signer_addr == s.address());
    REQUIRE(o.signature_type == 2);
}

TEST_CASE("build_limit_order_v2 applies builder_code and metadata", "[order][v2][build]") {
    auto s = test_signer();
    Bytes32 bc{}; bc[0] = 0xBB;
    Bytes32 md{}; md[31] = 0xDD;
    auto o = build_limit_order_v2(s, "1", "0.5", "10", Side::Buy, "0.01",
                                   SignatureType::EOA, nullptr, &bc, &md);
    REQUIRE(o.builder[0] == 0xBB);
    REQUIRE(o.metadata[31] == 0xDD);
}

TEST_CASE("sign_order_v2 rejects unknown chain", "[order][v2][sign]") {
    auto s = test_signer();
    OrderV2 o{}; o.token_id = "1";
    REQUIRE_THROWS_AS(sign_order_v2(s, o, 9999, false), std::invalid_argument);
}

TEST_CASE("sign_order_v2 differs between neg_risk and normal exchange", "[order][v2][sign]") {
    auto s = test_signer();
    OrderV2 o{}; o.token_id = "1"; o.timestamp = 1700000000;
    o.maker = o.signer_addr = s.address();
    auto sig_normal = sign_order_v2(s, o, 137, false);
    auto sig_neg    = sign_order_v2(s, o, 137, true);
    REQUIRE(sig_normal != sig_neg);
}

TEST_CASE("sign_order_v2 differs across chains despite shared exchange address", "[order][v2][sign]") {
    auto s = test_signer();
    OrderV2 o{}; o.token_id = "1"; o.timestamp = 1700000000;
    o.maker = o.signer_addr = s.address();
    auto sig_polygon = sign_order_v2(s, o, 137, false);
    auto sig_amoy    = sign_order_v2(s, o, 80002, false);
    REQUIRE(sig_polygon != sig_amoy);
}
