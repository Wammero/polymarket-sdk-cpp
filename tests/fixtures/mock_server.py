#!/usr/bin/env python3
"""
Mock Polymarket API server for integration tests.
Serves canned JSON responses for CLOB, Gamma, and Data API endpoints.
Started automatically by C++ test fixtures.

Usage: python3 mock_server.py <port>
"""

import json
import sys
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, parse_qs

# Global one-shot error injection: maps path → error type string.
# A test POSTs to /test-set-error to set an entry; the next GET consumes it.
_next_errors: dict = {}

# Canned responses matching real Polymarket API format

GAMMA_TAG = {
    "id": 1,
    "label": "Crypto",
    "slug": "crypto",
    "forceShow": False,
    "forceHide": False,
    "isCarousel": False,
}

GAMMA_MARKET = {
    # Identifiers
    "id": "12345",
    "question": "Will BTC hit 100k?",
    "slug": "btc-100k",
    "conditionId": "0xabcdef1234567890abcdef1234567890abcdef1234567890abcdef1234567890",
    "questionID": "0x1234567890abcdef1234567890abcdef1234567890abcdef1234567890abcdef",
    # Display
    "description": "Will Bitcoin reach $100,000 by end of 2025?",
    "image": "https://example.com/btc.png",
    "icon": "https://example.com/btc-icon.png",
    "category": "Crypto",
    # Outcomes
    "outcomes": '["Yes", "No"]',
    "outcomePrices": '["0.65", "0.35"]',
    "clobTokenIds": '["111111111111111111111111111111111111111111111111111111111111111111111111111111", "222222222222222222222222222222222222222222222222222222222222222222222222222222"]',
    # Bool flags (camelCase matching gamma_client.hpp hashmap)
    "active": True,
    "closed": False,
    "archived": False,
    "acceptingOrders": True,
    "negRisk": False,
    "new": False,
    "featured": False,
    "restricted": False,
    "ready": True,
    "funded": True,
    "wideFormat": False,
    "commentsEnabled": True,
    "notificationsEnabled": True,
    "automaticallyActive": True,
    "automaticallyResolved": False,
    "pendingDeployment": False,
    "deploying": False,
    "fpmmLive": False,
    "manualActivation": False,
    "clearBookOnStart": False,
    "negRiskOther": False,
    "cyom": False,
    "rfqEnabled": True,
    "enableOrderBook": True,
    # Volume / Liquidity
    "volumeNum": 5000000.0,
    "liquidityNum": 1000000.0,
    "volume24hr": 100000.0,
    "volume1wk": 500000.0,
    "volume1mo": 1500000.0,
    "volume1yr": 5000000.0,
    "volumeClob": 4000000.0,
    "volumeAmm": 1000000.0,
    "volume24hrClob": 80000.0,
    "volume1wkClob": 400000.0,
    "volume1moClob": 1200000.0,
    "volume1yrClob": 4000000.0,
    "volume24hrAmm": 20000.0,
    "volume1wkAmm": 100000.0,
    "volume1moAmm": 300000.0,
    "volume1yrAmm": 1000000.0,
    "liquidityClob": 800000.0,
    "liquidityAmm": 200000.0,
    # Order book
    "orderPriceMinTickSize": 0.01,
    "orderMinSize": 10.0,
    # Timestamps
    "endDate": "2025-12-31T00:00:00Z",
    "startDate": "2024-01-01T00:00:00Z",
    "createdAt": "2024-01-01T00:00:00Z",
    "updatedAt": "2024-06-01T00:00:00Z",
    "gameStartTime": "",
    "closedTime": "",
    "readyTimestamp": "2024-01-01T00:00:00Z",
    "fundedTimestamp": "2024-01-02T00:00:00Z",
    "acceptingOrdersTimestamp": "2024-01-03T00:00:00Z",
    "deployingTimestamp": "",
    "eventStartTime": "",
    # UMA
    "umaResolutionStatus": "",
    "umaEndDate": "",
    "umaBond": "",
    "umaReward": 0.0,
    # Fees
    "makerBaseFee": 0.0,
    "takerBaseFee": 0.0,
    "fee": "0",
    "customLiveness": 0,
    # Sports
    "gameId": "",
    "sportsMarketType": "binary",
    "line": "",
    "secondsDelay": 0,
    "teamAID": "",
    "teamBID": "",
    # Trading metrics
    "spread": 0.02,
    "bestBid": 0.64,
    "bestAsk": 0.66,
    "lastTradePrice": 0.65,
    "competitive": 0.9,
    "score": 95,
    # Rewards
    "rewardsMinSize": 10.0,
    "rewardsMaxSpread": 0.05,
    # Neg risk
    "negRiskMarketID": "",
    "negRiskRequestID": "",
    # Resolution
    "resolvedBy": "",
    "submitted_by": "",
    "resolutionSource": "",
    # Grouping
    "groupItemTitle": "",
    "groupItemThreshold": "",
    "groupItemRange": "",
    "marketGroup": 0,
    "curationOrder": 0,
    # Price changes
    "oneDayPriceChange": 0.01,
    "oneHourPriceChange": 0.002,
    "oneWeekPriceChange": 0.05,
    "oneMonthPriceChange": 0.12,
    "oneYearPriceChange": 0.45,
    # Extra strings
    "marketMakerAddress": "0x0000000000000000000000000000000000000000",
    "marketType": "binary",
    "formatType": "binary",
    "ammType": "",
    "denominationToken": "USDC",
    "creator": "0xf39Fd6e51aad88F6F4ce6aB8827279cffFb92266",
    "pastSlugs": "",
    "shortOutcomes": '["Y", "N"]',
    # Tags
    "tags": [GAMMA_TAG],
}

GAMMA_EVENT = {
    "id": "1",
    "slug": "btc-event",
    "title": "Test Event",
    "active": True,
    "closed": False,
    "archived": False,
    "volume": 1000000.0,
    "liquidity": 500000.0,
    "markets": [GAMMA_MARKET],
    "tags": [GAMMA_TAG],
}

GAMMA_SERIES = {
    "id": "series1",
    "slug": "btc-series",
    "title": "BTC Series",
    "active": True,
    "closed": False,
    "archived": False,
    "volume": 5000000.0,
    "liquidity": 2000000.0,
}

GAMMA_TEAM = {
    "id": 1,
    "name": "Lakers",
    "league": "NBA",
    "record": "30-10",
    "logo": "https://example.com/lakers.png",
    "abbreviation": "LAL",
    "alias": "lakers",
}

BOOK_RESPONSE = {
    "market": "0xabcdef",
    "asset_id": "111111",
    "timestamp": "1711900800000",
    "bids": [
        {"price": "0.64", "size": "1000.0"},
        {"price": "0.63", "size": "2000.0"},
    ],
    "asks": [
        {"price": "0.66", "size": "500.0"},
        {"price": "0.67", "size": "1500.0"},
    ],
    "min_order_size": "1",
    "tick_size": "0.01",
    "neg_risk": False,
}

TICK_SIZE_RESPONSE = {"minimum_tick_size": 0.01}
NEG_RISK_RESPONSE = {"neg_risk": False}
FEE_RATE_RESPONSE = {"base_fee": 0}
MIDPOINT_RESPONSE = {"mid": "0.65"}
SPREAD_RESPONSE = {"spread": "0.02"}
LAST_TRADE_RESPONSE = {"price": "0.65"}

LEADERBOARD_RESPONSE = [
    {"rank": "1", "proxyWallet": "0xaaa111", "vol": 500000, "pnl": 50000,
     "userName": "Alice", "xUsername": "alice_trades", "verifiedBadge": True},
    {"rank": "2", "proxyWallet": "0xbbb222", "vol": 300000, "pnl": 30000},
]

TRADES_RESPONSE = [
    {
        "proxyWallet": "0xaaa111", "side": "BUY", "asset": "token1",
        "conditionId": "0xcond1", "size": 100.0, "price": 0.65,
        "timestamp": 1711900800, "title": "Will BTC hit 100k?",
        "outcome": "Yes", "outcomeIndex": 0
    },
]

POSITIONS_RESPONSE = [
    {
        "proxyWallet": "0xaaa111", "asset": "token1", "conditionId": "0xcond1",
        "size": 100.0, "avgPrice": 0.65, "initialValue": 65.0,
        "currentValue": 70.0, "cashPnl": 5.0, "percentPnl": 0.077,
        "totalBought": 65.0, "realizedPnl": 0.0, "percentRealizedPnl": 0.0,
        "curPrice": 0.70, "redeemable": False, "mergeable": False,
        "negativeRisk": False, "title": "Will BTC hit 100k?",
        "outcome": "Yes", "outcomeIndex": 0,
        "eventId": "event1", "eventSlug": "btc-event",
        "endDate": "2025-12-31T00:00:00Z"
    },
]

CLOSED_POSITIONS_RESPONSE = [
    {
        "proxyWallet": "0xaaa111", "asset": "token_closed", "conditionId": "0xcond2",
        "avgPrice": 0.30, "totalBought": 30.0, "realizedPnl": 70.0,
        "curPrice": 1.0, "timestamp": 1711900800,
        "title": "Resolved market", "outcome": "Yes", "outcomeIndex": 0
    },
]

ACTIVITY_RESPONSE = [
    {
        "proxyWallet": "0xaaa111", "timestamp": 1711900800, "type": "BUY",
        "size": 100.0, "usdcSize": 65.0, "price": 0.65,
        "asset": "token1", "side": "BUY", "outcomeIndex": 0,
        "conditionId": "0xcond1", "title": "Will BTC hit 100k?", "outcome": "Yes"
    },
]

HOLDERS_RESPONSE = [
    {
        "token": "token1",
        "holders": [
            {"proxyWallet": "0xaaa111", "asset": "token1", "amount": 100.0,
             "outcomeIndex": 0, "name": "Alice"},
            {"proxyWallet": "0xbbb222", "asset": "token1", "amount": 50.0,
             "outcomeIndex": 0},
        ]
    }
]

PORTFOLIO_VALUE_RESPONSE = [
    {"user": "0xaaa111", "value": 70000.0}
]

TRADED_RESPONSE = {"user": "0xaaa111", "traded": 42}

OPEN_INTEREST_RESPONSE = [
    {"market": "token1", "value": 50000.0},
    {"market": "token2", "value": 30000.0},
]

LIVE_VOLUME_RESPONSE = [
    {
        "total": 100000.0,
        "markets": [
            {"market": "token1", "value": 60000.0},
            {"market": "token2", "value": 40000.0},
        ]
    }
]

BUILDER_LEADERBOARD_RESPONSE = [
    {"rank": "1", "builder": "0xbuilder1", "volume": 5000000.0, "name": "Builder One"},
    {"rank": "2", "builder": "0xbuilder2", "volume": 3000000.0},
]

BUILDER_VOLUME_RESPONSE = [
    {"date": "2024-03-01", "volume": 1000000.0},
    {"date": "2024-03-02", "volume": 1200000.0},
]

CLOB_MARKET = {
    "enable_order_book": True,
    "active": True,
    "closed": False,
    "archived": False,
    "accepting_orders": True,
    "minimum_order_size": 1.0,
    "minimum_tick_size": 0.01,
    "condition_id": "0xabcdef",
    "question_id": "0x123456",
    "question": "Test market?",
    "description": "Test market description",
    "market_slug": "test-market",
    "end_date_iso": "2025-12-31T00:00:00Z",
    "icon": "https://example.com/icon.png",
    "image": "https://example.com/image.png",
    "neg_risk": False,
    "maker_base_fee": 0.0,
    "taker_base_fee": 0.0,
    "notifications_enabled": True,
    "seconds_delay": 0,
    "is_50_50_outcome": False,
    "tokens": [
        {"token_id": "111", "outcome": "Yes", "price": 0.65, "winner": False},
        {"token_id": "222", "outcome": "No", "price": 0.35, "winner": False},
    ],
    "tags": ["crypto", "bitcoin"],
}

MARKETS_PAGE = {
    "data": [
        {
            "enable_order_book": True, "active": True, "closed": False,
            "archived": False, "accepting_orders": True,
            "minimum_order_size": 1.0, "minimum_tick_size": 0.01,
            "condition_id": "0xabcdef",
            "question_id": "0x123456",
            "question": "Test market?",
            "tokens": [{"token_id": "111", "outcome": "Yes"}],
        }
    ],
    "next_cursor": "MQ==",
    "limit": 100,
    "count": 1,
}


class MockHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass  # silence logs

    def respond_json(self, data, status=200):
        body = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def respond_text(self, text, status=200):
        body = text.encode()
        self.send_response(status)
        self.send_header("Content-Type", "text/plain")
        self.end_headers()
        self.wfile.write(body)

    def respond_raw_json(self, raw, status=200):
        """Send a raw byte string as application/json (for error injection)."""
        body = raw if isinstance(raw, bytes) else raw.encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def maybe_inject_error(self, err):
        """If err is set, send an error response and return True."""
        if not err:
            return False
        if err == "parse":
            # Invalid UTF-8 bytes: simdjson rejects these at the iterate() stage (UTF8_ERROR)
            self.respond_raw_json(b"\xfe\xff")
        elif err == "nonarray":
            self.respond_raw_json(b"{}")
        elif err == "nonobj_elem":
            self.respond_raw_json(b"[42]")
        elif err == "nonobject":
            self.respond_raw_json(b"[]")
        return True

    def maybe_inject_next_error(self, path):
        """Consume and inject a one-shot error registered for *path*. Returns True if injected."""
        err = _next_errors.pop(path, None)
        return self.maybe_inject_error(err)

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path.rstrip("/")
        params = parse_qs(parsed.query)

        # Root
        if path == "":
            self.respond_text("OK")

        # =====================================================
        # Gamma Markets
        # =====================================================
        elif path == "/markets" and "next_cursor" in params:
            # CLOB paginated markets request (distinguishable by cursor param)
            self.respond_json(MARKETS_PAGE)
        elif path == "/markets":
            slugs = params.get("slug", [])
            err = next((s[len("_err_"):] for s in slugs if s.startswith("_err_")), None)
            if self.maybe_inject_error(err):
                pass
            elif "offset" in params and int(params["offset"][0]) > 0:
                self.respond_json([])
            else:
                self.respond_json([GAMMA_MARKET])
        elif path.startswith("/markets/") and path.endswith("/tags"):
            market_id = path[len("/markets/"):-len("/tags")]
            if market_id.startswith("_err_"):
                self.maybe_inject_error(market_id[len("_err_"):])
            else:
                self.respond_json([GAMMA_TAG])
        elif path.startswith("/markets/slug/"):
            self.respond_json(GAMMA_MARKET)
        elif path.count("/") == 2 and path.startswith("/markets/"):
            market_id = path.split("/")[-1]
            if market_id.startswith("_err_"):
                self.maybe_inject_error(market_id[len("_err_"):])
            else:
                # Return CLOB_MARKET (snake_case) so both GammaClient (ignores unknown keys)
                # and ClobClient (Glaze with error_on_unknown_keys=false) can parse it.
                self.respond_json(CLOB_MARKET)

        # =====================================================
        # Gamma Events
        # =====================================================
        elif path == "/events":
            slugs = params.get("slug", [])
            err = next((s[len("_err_"):] for s in slugs if s.startswith("_err_")), None)
            if self.maybe_inject_error(err):
                pass
            elif "offset" in params and int(params["offset"][0]) > 0:
                self.respond_json([])
            else:
                self.respond_json([GAMMA_EVENT])
        elif path.startswith("/events/") and path.endswith("/tags"):
            self.respond_json([GAMMA_TAG])
        elif path.startswith("/events/slug/"):
            self.respond_json(GAMMA_EVENT)
        elif path.count("/") == 2 and path.startswith("/events/"):
            event_id = path.split("/")[-1]
            if event_id.startswith("_err_"):
                self.maybe_inject_error(event_id[len("_err_"):])
            else:
                self.respond_json(GAMMA_EVENT)

        # =====================================================
        # Gamma Tags
        # =====================================================
        elif path == "/tags":
            order = params.get("order", [None])[0]
            err = order[len("_err_"):] if order and order.startswith("_err_") else None
            if self.maybe_inject_error(err):
                pass
            else:
                self.respond_json([GAMMA_TAG])
        elif path.startswith("/tags/slug/"):
            slug = path[len("/tags/slug/"):]
            if slug.startswith("_err_"):
                self.maybe_inject_error(slug[len("_err_"):])
            else:
                self.respond_json(GAMMA_TAG)
        elif path.count("/") == 2 and path.startswith("/tags/"):
            tag_id = path.split("/")[-1]
            if tag_id.startswith("_err_"):
                self.maybe_inject_error(tag_id[len("_err_"):])
            else:
                self.respond_json(GAMMA_TAG)

        # =====================================================
        # Gamma Series
        # =====================================================
        elif path == "/series":
            if not self.maybe_inject_next_error("/series"):
                self.respond_json([GAMMA_SERIES])
        elif path.count("/") == 2 and path.startswith("/series/"):
            series_id = path.split("/")[-1]
            if series_id.startswith("_err_"):
                self.maybe_inject_error(series_id[len("_err_"):])
            else:
                self.respond_json(GAMMA_SERIES)

        # =====================================================
        # Gamma Teams / Sports / Status
        # =====================================================
        elif path == "/teams":
            if not self.maybe_inject_next_error("/teams"):
                self.respond_json([GAMMA_TEAM])
        elif path == "/sports/market-types":
            self.respond_json(["binary", "multi"])
        elif path == "/sports":
            self.respond_json([])
        elif path == "/status":
            self.respond_text("OK")

        # =====================================================
        # CLOB API
        # =====================================================
        elif path == "/book":
            self.respond_json(BOOK_RESPONSE)
        elif path == "/tick-size":
            self.respond_json(TICK_SIZE_RESPONSE)
        elif path == "/neg-risk":
            self.respond_json(NEG_RISK_RESPONSE)
        elif path == "/fee-rate":
            self.respond_json(FEE_RATE_RESPONSE)
        elif path == "/midpoint":
            self.respond_json(MIDPOINT_RESPONSE)
        elif path == "/spread":
            self.respond_json(SPREAD_RESPONSE)
        elif path == "/last-trade-price":
            self.respond_json(LAST_TRADE_RESPONSE)
        elif path == "/time":
            self.respond_json({"time": "1711900800000"})
        elif path == "/version":
            self.respond_json({"version": 2})
        elif path == "/price":
            self.respond_json({"price": "0.65"})
        elif path == "/prices":
            self.respond_json({"111": "0.65", "222": "0.35"})
        elif path == "/prices-history":
            self.respond_json({"history": [{"t": 1711900800000, "p": 0.65}]})
        elif path == "/simplified-markets":
            self.respond_json({"data": [{"condition_id": "0xcond1", "active": True, "closed": False, "archived": False, "accepting_orders": True}], "next_cursor": "LTE=", "limit": 100, "count": 1})
        elif path == "/sampling-simplified-markets":
            self.respond_json({"data": [{"condition_id": "0xcond1", "active": True, "closed": False, "archived": False, "accepting_orders": True}], "next_cursor": "LTE=", "limit": 100, "count": 1})
        elif path == "/sampling-markets":
            self.respond_json(MARKETS_PAGE)
        elif path.startswith("/markets"):
            self.respond_json(MARKETS_PAGE)

        # =====================================================
        # Authenticated CLOB endpoints
        # =====================================================
        elif path == "/data/orders":
            self.respond_json({"data": [], "next_cursor": "LTE=", "limit": 100, "count": 0})
        elif path == "/data/trades":
            self.respond_json({"data": [], "next_cursor": "LTE=", "limit": 100, "count": 0})
        elif path.startswith("/data/order/"):
            self.respond_json({"id": "order1", "status": "live", "owner": "0xabc", "market": "0xmkt", "asset_id": "token1", "side": "BUY", "original_size": "100", "size_matched": "0", "price": "0.65", "outcome": "Yes"})
        elif path == "/balance-allowance":
            self.respond_json({"balance": "1000", "allowances": {}})

        # =====================================================
        # Data API
        # =====================================================
        elif path == "/v1/leaderboard":
            self.respond_json(LEADERBOARD_RESPONSE)
        elif path == "/v1/builders/leaderboard":
            self.respond_json(BUILDER_LEADERBOARD_RESPONSE)
        elif path == "/v1/builders/volume":
            self.respond_json(BUILDER_VOLUME_RESPONSE)
        elif path == "/trades":
            self.respond_json(TRADES_RESPONSE)
        elif path == "/positions":
            self.respond_json(POSITIONS_RESPONSE)
        elif path == "/closed-positions":
            self.respond_json(CLOSED_POSITIONS_RESPONSE)
        elif path == "/activity":
            self.respond_json(ACTIVITY_RESPONSE)
        elif path == "/holders":
            self.respond_json(HOLDERS_RESPONSE)
        elif path == "/value":
            self.respond_json(PORTFOLIO_VALUE_RESPONSE)
        elif path == "/traded":
            self.respond_json(TRADED_RESPONSE)
        elif path == "/oi":
            self.respond_json(OPEN_INTEREST_RESPONSE)
        elif path == "/live-volume":
            self.respond_json(LIVE_VOLUME_RESPONSE)

        else:
            self.respond_json({"error": f"unknown path: {path}"}, 404)

    def do_POST(self):
        content_len = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(content_len) if content_len else b""

        if self.path == "/test-set-error":
            data = json.loads(body) if body else {}
            _next_errors[data["path"]] = data["err"]
            self.respond_json({"ok": True})
        elif self.path.startswith("/order"):
            self.respond_json({
                "success": True, "orderID": "test-order-123",
                "status": "live", "errorMsg": "",
                "makingAmount": "", "takingAmount": "",
                "transactionHashes": [], "tradeIds": []
            })
        elif self.path == "/prices":
            self.respond_json({"111": "0.65", "222": "0.35"})
        elif self.path == "/books":
            self.respond_json([BOOK_RESPONSE])
        elif self.path == "/midpoints":
            self.respond_json({"111": "0.65", "222": "0.35"})
        elif self.path == "/spreads":
            self.respond_json({"111": "0.02", "222": "0.03"})
        elif self.path == "/last-trades-prices":
            self.respond_json([{"price": "0.65"}, {"price": "0.35"}])
        else:
            self.respond_json({"error": "not found"}, 404)

    def do_PUT(self):
        content_len = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(content_len) if content_len else b""
        self.respond_json({"ok": True})

    def do_DELETE(self):
        content_len = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(content_len) if content_len else b""

        if "cancel-all" in self.path:
            self.respond_json({"canceled": ["order1"], "not_canceled": {}})
        elif "order" in self.path:
            self.respond_json({"canceled": ["order1"], "not_canceled": {}})
        else:
            self.respond_json({"error": "not found"}, 404)


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 18080
    server = HTTPServer(("127.0.0.1", port), MockHandler)
    print(f"Mock server on port {port}", flush=True)
    server.serve_forever()
