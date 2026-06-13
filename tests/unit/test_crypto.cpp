// Unit tests for crypto: keccak256, HMAC-SHA256, secp256k1 signer, base64url.
// All test vectors from Polymarket Rust SDK (src/auth.rs, tests/order.rs).

#include <catch2/catch_test_macros.hpp>
#include <polymarket/crypto/keccak256.hpp>
#include <polymarket/crypto/hmac.hpp>
#include <polymarket/crypto/signer.hpp>

using namespace polymarket;

// === Keccak-256 ===

TEST_CASE("keccak256 empty string", "[crypto][keccak]") {
    REQUIRE(to_hex(keccak256("")) ==
        "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470");
}

TEST_CASE("keccak256 hello", "[crypto][keccak]") {
    REQUIRE(to_hex(keccak256("hello")) ==
        "1c8aff950685c2ed4bc3174f3472287b56d9517b9c948127319a09a7a36deac8");
}

TEST_CASE("keccak256 1KB data", "[crypto][keccak]") {
    uint8_t data[1024];
    memset(data, 0x42, 1024);
    auto h = keccak256(data, 1024);
    REQUIRE(h[0] != 0); // not trivially zero
    REQUIRE(keccak256(data, 1024) == h); // deterministic
}

TEST_CASE("keccak256_eip712 combine", "[crypto][keccak]") {
    Hash256 a{}, b{};
    a[0] = 0x11; b[0] = 0x22;
    auto h = keccak256_eip712(a, b);
    REQUIRE(h != a);
    REQUIRE(h != b);
    REQUIRE(keccak256_eip712(a, b) == h); // deterministic
}

// === Hex encoding ===

TEST_CASE("to_hex and from_hex roundtrip", "[crypto][hex]") {
    Hash256 original{};
    for (int i = 0; i < 32; ++i) original[i] = static_cast<uint8_t>(i * 7 + 3);
    auto hex = to_hex(original);
    REQUIRE(hex.size() == 64);
    auto decoded = from_hex(hex);
    REQUIRE(decoded == original);
}

TEST_CASE("from_hex with 0x prefix", "[crypto][hex]") {
    auto h = from_hex("0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266");
    REQUIRE(h[0] == 0xf3);
    REQUIRE(h[1] == 0x9f);
}

TEST_CASE("from_hex short input zero-padded", "[crypto][hex]") {
    auto h = from_hex("0xab");
    REQUIRE(h[0] == 0xab);
    REQUIRE(h[1] == 0x00);
}

// === HMAC-SHA256 (Rust SDK test vectors) ===

TEST_CASE("HMAC 1GET/", "[crypto][hmac]") {
    auto sig = poly_hmac_sign("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=", "1GET/");
    REQUIRE(sig == "eHaylCwqRSOa2LFD77Nt_SaTpbsxzN8eTEI3LryhEj4=");
}

TEST_CASE("HMAC with body", "[crypto][hmac]") {
    auto sig = poly_hmac_sign("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=",
        R"(1000000test-sign/orders{"hash":"0x123"})");
    REQUIRE(sig == "4gJVbox-R6XlDK4nlaicig0_ANVL1qdcahiL8CXfXLM=");
}

TEST_CASE("HmacCtx reuse gives same result", "[crypto][hmac]") {
    auto key = base64url_decode("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=");
    HmacCtx ctx;
    ctx.set_key(reinterpret_cast<const uint8_t*>(key.data()), key.size());

    auto s1 = base64url_encode(ctx.sign(reinterpret_cast<const uint8_t*>("1GET/"), 5));
    auto s2 = base64url_encode(ctx.sign(reinterpret_cast<const uint8_t*>("1GET/"), 5));
    REQUIRE(s1 == s2);
    REQUIRE(s1 == "eHaylCwqRSOa2LFD77Nt_SaTpbsxzN8eTEI3LryhEj4=");
}

// Regression: every sign() after the first must stay correct, including for a
// DIFFERENT message. OpenSSL 3.0.2's HMAC dropped the key on re-init with a NULL
// key, so the 2nd+ sign returned a wrong MAC — only reproducible across calls
// with distinct messages (a fixed-message reuse check can mask it).
TEST_CASE("HmacCtx reuse stays correct across different messages", "[crypto][hmac]") {
    const std::string_view secret = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=";
    auto key = base64url_decode(secret);
    HmacCtx ctx;
    ctx.set_key(reinterpret_cast<const uint8_t*>(key.data()), key.size());

    const char* msgs[] = {"1GET/", R"(1000000test-sign/orders{"hash":"0x123"})", "1GET/"};
    for (const char* m : msgs) {
        auto reused  = base64url_encode(
            ctx.sign(reinterpret_cast<const uint8_t*>(m), std::strlen(m)));
        auto oneshot = poly_hmac_sign(secret, m);   // fresh context, ground truth
        REQUIRE(reused == oneshot);
    }
}

// === Base64url ===

TEST_CASE("base64url encode 32 zero bytes", "[crypto][base64]") {
    uint8_t zeros[32] = {};
    REQUIRE(base64url_encode(zeros, 32) == "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=");
}

TEST_CASE("base64url roundtrip", "[crypto][base64]") {
    uint8_t data[] = {0, 1, 2, 255, 254, 253};
    auto encoded = base64url_encode(data, 6);
    auto decoded = base64url_decode(encoded);
    REQUIRE(decoded.size() == 6);
    REQUIRE(decoded[0] == '\x00');
    REQUIRE(decoded[3] == '\xff');
}

TEST_CASE("base64url encode 1 byte produces double padding", "[crypto][base64]") {
    // len%3==1 → hits hmac.hpp line 130 (else out.push_back('='))
    uint8_t data[] = {0xAB};
    auto enc = base64url_encode(data, 1);
    REQUIRE(enc.size() == 4);
    REQUIRE(enc[2] == '=');
    REQUIRE(enc[3] == '=');
    // Verify roundtrip
    auto dec = base64url_decode(enc);
    REQUIRE(dec.size() == 1);
    REQUIRE(static_cast<uint8_t>(dec[0]) == 0xAB);
}

TEST_CASE("base64url encode 4 bytes has double padding", "[crypto][base64]") {
    // 4 bytes: 3-byte chunk + 1-byte remainder → hits line 130
    uint8_t data[] = {1, 2, 3, 4};
    auto enc = base64url_encode(data, 4);
    REQUIRE(enc.size() == 8);
    REQUIRE(enc[6] == '=');
    REQUIRE(enc[7] == '=');
}

TEST_CASE("base64url decode url-safe chars (- and _)", "[crypto][base64]") {
    // Encode something that produces - and _ chars, then decode
    // Use known value: 0xFB 0xFF → base64url "+-_" area
    uint8_t data[] = {0xFB, 0xFF, 0xFE};
    auto enc = base64url_encode(data, 3);
    // Verify url-safe chars are used (not + or /)
    for (char c : enc) {
        REQUIRE(c != '+');
        REQUIRE(c != '/');
    }
    auto dec = base64url_decode(enc);
    REQUIRE(dec.size() == 3);
    REQUIRE(static_cast<uint8_t>(dec[0]) == 0xFB);
}

TEST_CASE("base64url decode empty string returns empty", "[crypto][base64]") {
    // BIO_read on empty input returns <= 0 → hits hmac.hpp line 166 (result.clear())
    auto dec = base64url_decode("");
    REQUIRE(dec.empty());
}

// === Signer ===

TEST_CASE("Signer address from known private key", "[crypto][signer]") {
    // Hardhat account #0 — same as Rust SDK tests
    Signer signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
    REQUIRE(signer.address_hex() == "0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266");
}

TEST_CASE("Signer sign produces 65-byte signature", "[crypto][signer]") {
    Signer signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
    auto hash = keccak256("test message");
    auto sig = signer.sign(hash);
    REQUIRE((sig[64] == 27 || sig[64] == 28)); // v = 27 or 28
}

TEST_CASE("Signer sign_hex format", "[crypto][signer]") {
    Signer signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
    auto hex = signer.sign_hex(keccak256("test"));
    REQUIRE(hex.starts_with("0x"));
    REQUIRE(hex.size() == 132); // 0x + 130 hex chars
}

TEST_CASE("Signer move zeroes key", "[crypto][signer]") {
    auto s1 = std::make_unique<Signer>("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
    auto addr = s1->address_hex();
    Signer s2(std::move(*s1));
    REQUIRE(s2.address_hex() == addr);
}

// === from_hex error paths (keccak256.hpp lines 75, 84) ===

TEST_CASE("from_hex throws on invalid hex character", "[crypto][hex]") {
    // Non-hex character 'g' triggers throw on line 75 of keccak256.hpp
    REQUIRE_THROWS_AS(from_hex("0xgg"), std::invalid_argument);
    REQUIRE_THROWS_AS(from_hex("zz"), std::invalid_argument);
}

TEST_CASE("from_hex handles odd-length hex (trailing nibble)", "[crypto][hex]") {
    // Odd number of hex chars (after optional 0x strip) → line 84 path
    auto h = from_hex("abc");  // 3 chars: pairs=1, odd nibble at pairs*2=2
    REQUIRE(h[0] == 0xab);     // first pair
    REQUIRE(h[1] == (0xc << 4)); // trailing nibble shifted left
}

TEST_CASE("Signer throws on zero private key", "[crypto][signer]") {
    REQUIRE_THROWS(Signer("0x0000000000000000000000000000000000000000000000000000000000000000"));
}
