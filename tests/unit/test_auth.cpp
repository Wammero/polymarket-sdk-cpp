// Unit tests for authentication: L1 (EIP-712), L2 (HMAC), Builder.
// All test vectors from Polymarket Rust SDK (src/auth.rs).

#include <catch2/catch_test_macros.hpp>
#include <polymarket/auth/l1_auth.hpp>
#include <polymarket/auth/l2_auth.hpp>
#include <polymarket/auth/builder_auth.hpp>

using namespace polymarket;

static Signer test_signer() {
    return Signer("0xac0974bec39a17e36ba4a6b4d238ff944bacb478cbed5efcae784d7bf4f2ff80");
}

// === L1 Auth (EIP-712 wallet signature) ===

TEST_CASE("L1 auth AMOY chain", "[auth][l1]") {
    auto s = test_signer();
    auto h = l1_auth_headers(s, 80002, 23, "10000000");
    REQUIRE(h.poly_address == "0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266");
    REQUIRE(h.poly_nonce == "23");
    REQUIRE(h.poly_timestamp == "10000000");
    REQUIRE(h.poly_signature ==
        "0xf62319a987514da40e57e2f4d7529f7bac38f0355bd88bb5adbb3768d80de6c1"
        "682518e0af677d5260366425f4361e7b70c25ae232aff0ab2331e2b164a1aedc1b");
}

TEST_CASE("L1 auth POLYGON chain", "[auth][l1]") {
    auto s = test_signer();
    auto h = l1_auth_headers(s, 137, 0, "100000");
    REQUIRE(h.poly_signature ==
        "0xfdfb5abf512e439ea61c8595c18e527e718bf16010acf57cef51d09e15893098"
        "275d3c6f73038f36ec0cd0ce55436fca14dc64b11611f4dce896e354207508cc1b");
}

TEST_CASE("L1 auth different chain gives different signature", "[auth][l1]") {
    auto s = test_signer();
    auto h1 = l1_auth_headers(s, 137, 0, "100000");
    auto h2 = l1_auth_headers(s, 80002, 0, "100000");
    REQUIRE(h1.poly_signature != h2.poly_signature);
}

TEST_CASE("L1 auth headers to_map", "[auth][l1]") {
    auto s = test_signer();
    auto h = l1_auth_headers(s, 137, 0, "100000");
    auto m = h.to_map();
    REQUIRE(m.count("POLY_ADDRESS") == 1);
    REQUIRE(m.count("POLY_SIGNATURE") == 1);
    REQUIRE(m.count("POLY_TIMESTAMP") == 1);
    REQUIRE(m.count("POLY_NONCE") == 1);
}

// === L2 Auth (HMAC request signing) ===

TEST_CASE("L2 auth headers match Rust SDK", "[auth][l2]") {
    L2Auth auth("0xf39fd6e51aad88f6f4ce6ab8827279cfffb92266", Credentials{
        .apiKey = "00000000-0000-0000-0000-000000000000",
        .secret = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=",
        .passphrase = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    });
    auto h = auth.headers("GET", "/", "", "1");
    REQUIRE(h.poly_address == "0xf39fd6e51aad88f6f4ce6ab8827279cfffb92266");
    REQUIRE(h.poly_api_key == "00000000-0000-0000-0000-000000000000");
    REQUIRE(h.poly_signature == "eHaylCwqRSOa2LFD77Nt_SaTpbsxzN8eTEI3LryhEj4=");
    REQUIRE(h.poly_timestamp == "1");
}

TEST_CASE("L2 build_message format", "[auth][l2]") {
    REQUIRE(L2Auth::build_message("1", "GET", "/") == "1GET/");
    REQUIRE(L2Auth::build_message("100", "POST", "/order", R"({"a":1})")
            == R"(100POST/order{"a":1})");
    REQUIRE(L2Auth::build_message("0", "DELETE", "/cancel-all") == "0DELETE/cancel-all");
}

TEST_CASE("L2 different method gives different signature", "[auth][l2]") {
    L2Auth auth("addr", Credentials{"k", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=", "p"});
    auto h1 = auth.headers("GET", "/orders", "", "1");
    auto h2 = auth.headers("POST", "/orders", "", "1");
    REQUIRE(h1.poly_signature != h2.poly_signature);
}

// === Builder Auth ===

TEST_CASE("Builder auth matches L2 for same input", "[auth][builder]") {
    Credentials creds{
        .apiKey = "00000000-0000-0000-0000-000000000000",
        .secret = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=",
        .passphrase = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    };
    BuilderAuth builder(creds);
    auto h = builder.headers("GET", "/", "", "1");
    REQUIRE(h.poly_builder_signature == "eHaylCwqRSOa2LFD77Nt_SaTpbsxzN8eTEI3LryhEj4=");
}
