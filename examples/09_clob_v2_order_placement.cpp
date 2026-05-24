// Example 09: V2 CLOB — order placement against the V2 exchange (pUSD).
//
// Required env vars:
//   POLY_PRIVATE_KEY, POLY_API_KEY, POLY_SECRET, POLY_PASSPHRASE, POLY_PROXY_WALLET
// Optional:
//   POLY_TOKEN_YES        (pin a market)
//   POLY_BUILDER_CODE     (32-byte hex, builder fee attribution)

#include <polymarket/clob/authenticated_client.hpp>
#include <polymarket/gamma/gamma_client.hpp>
#include <polymarket/types/enums.hpp>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace polymarket;

static std::string require_env(const char* name) {
    const char* v = std::getenv(name);
    if (!v || *v == '\0') {
        fprintf(stderr, "Missing env var: %s\n", name);
        std::exit(1);
    }
    return v;
}

static const char* opt_env(const char* name) {
    const char* v = std::getenv(name);
    return (v && *v) ? v : nullptr;
}

static Bytes32 parse_bytes32(std::string_view hex) {
    if (hex.size() >= 2 && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X'))
        hex.remove_prefix(2);
    if (hex.size() != 64)
        throw std::invalid_argument("parse_bytes32: expected 64 hex chars");
    Bytes32 out{};
    auto hex2nib = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        throw std::invalid_argument("parse_bytes32: non-hex char");
    };
    for (size_t i = 0; i < 32; ++i)
        out[i] = (hex2nib(hex[i*2]) << 4) | hex2nib(hex[i*2 + 1]);
    return out;
}

int main() {
    const auto private_key  = require_env("POLY_PRIVATE_KEY");
    const auto proxy_wallet = require_env("POLY_PROXY_WALLET");

    Credentials creds;
    creds.apiKey     = require_env("POLY_API_KEY");
    creds.secret     = require_env("POLY_SECRET");
    creds.passphrase = require_env("POLY_PASSPHRASE");

    Signer signer(private_key);
    printf("Wallet:    %s\n", signer.address_hex().c_str());
    printf("Funder:    %s\n", proxy_wallet.c_str());

    AuthenticatedClobClient clob(signer, creds, proxy_wallet,
        137, std::string(CLOB_V2_API_URL));

    auto proto = clob.get_protocol_version();
    if (!proto) {
        fprintf(stderr, "Failed to probe /version: %s\n", proto.error().message().c_str());
        return 1;
    }
    printf("Protocol:  v%u (%s)\n", *proto, clob.is_v2() ? "V2 — pUSD" : "V1 — USDC.e");
    if (*proto < 2) {
        fprintf(stderr, "ERROR: expected V2 server. Use CLOB_API_URL for V1.\n");
        return 1;
    }

    std::string token_id;
    if (auto pinned = opt_env("POLY_TOKEN_YES")) {
        token_id = pinned;
        printf("Token:     %s (from POLY_TOKEN_YES)\n", token_id.c_str());
    } else {
        GammaClient gamma;
        MarketsFilter f;
        f.limit = 1; f.active = true; f.order = "volume"; f.ascending = false;
        auto markets = gamma.get_markets(f);
        if (!markets || markets->data.empty()) {
            fprintf(stderr, "No live market available\n"); return 1;
        }
        auto& m = markets->data[0];
        printf("Market:    %.*s\n", (int)m.question.size(), m.question.data());
        std::string_view ids(m.clob_token_ids);
        size_t start = ids.find('"');
        size_t end   = (start != std::string_view::npos) ? ids.find('"', start + 1) : std::string_view::npos;
        if (start == std::string_view::npos || end == std::string_view::npos) {
            fprintf(stderr, "clob_token_ids parse failed\n"); return 1;
        }
        token_id = std::string(ids.substr(start + 1, end - start - 1));
        printf("Token:     %s\n", token_id.c_str());
    }

    Bytes32 builder_code{};
    const Bytes32* builder_ptr = nullptr;
    if (auto bc = opt_env("POLY_BUILDER_CODE")) {
        builder_code = parse_bytes32(bc);
        builder_ptr = &builder_code;
        printf("Builder:   %s\n", bc);
    }

    printf("\n=== Place V2 GTC limit order ===\n");
    auto signed_order = clob.build_order_v2(
        token_id, "0.05", "10", Side::Buy, OrderType::GTC,
        0, builder_ptr, nullptr);

    if (!signed_order) {
        fprintf(stderr, "build_order_v2 failed: %s\n", signed_order.error().message().c_str());
        return 1;
    }
    printf("Signed:    salt=%lu  ts=%lu  sig=%s...\n",
        signed_order->order.salt, signed_order->order.timestamp,
        signed_order->signature.substr(0, 20).c_str());

    auto placed = clob.place_order_v2(*signed_order);
    if (!placed) {
        fprintf(stderr, "place_order_v2 failed: %s\n", placed.error().message().c_str());
        return 1;
    }
    printf("Placed:    %s (status=%s)\n",
        placed->orderID.c_str(), placed->status.c_str());

    auto cancelled = clob.cancel_order(placed->orderID);
    if (!cancelled) {
        fprintf(stderr, "cancel_order failed: %s\n", cancelled.error().message().c_str());
        return 1;
    }
    printf("Cancelled: %s\n", placed->orderID.c_str());

    printf("\nDone.\n");
    return 0;
}
