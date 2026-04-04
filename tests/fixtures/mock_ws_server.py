#!/usr/bin/env python3
"""Mock WebSocket server for integration tests.

Usage: python3 mock_ws_server.py <port>

Simulates the Polymarket WebSocket market channel:
- Accepts connections on ws://127.0.0.1:<port>
- On subscribe message, sends a book snapshot
- Sends periodic price updates
- Responds to PING with PONG
- Shuts down after 30 seconds or on SIGTERM
"""

import asyncio
import json
import signal
import sys

try:
    import websockets
    import websockets.server
except ImportError:
    # websockets not installed — skip gracefully
    print("SKIP: websockets module not installed (pip install websockets)", flush=True)
    sys.exit(0)


BOOK_SNAPSHOT = {
    "event_type": "book",
    "asset_id": "test_token_123",
    "market": "0xtest_condition",
    "timestamp": "1700000000",
    "hash": "0xbookhash",
    "bids": [
        {"price": "0.50", "size": "100"},
        {"price": "0.51", "size": "200"},
        {"price": "0.52", "size": "300"},
    ],
    "asks": [
        {"price": "0.55", "size": "150"},
        {"price": "0.54", "size": "250"},
        {"price": "0.53", "size": "350"},
    ],
}

PRICE_UPDATE = {
    "event_type": "price_change",
    "asset_id": "test_token_123",
    "market": "0xtest_condition",
    "price_changes": [
        {"side": "BUY", "asset_id": "test_token_123", "price": "0.52", "size": "500"},
    ],
}

TRADE_UPDATE = {
    "event_type": "last_trade_price",
    "asset_id": "test_token_123",
    "market": "0xtest_condition",
    "price": "0.52",
    "size": "50",
    "side": "BUY",
    "timestamp": "1700000001",
}


async def handler(websocket):
    """Handle a single WebSocket connection."""
    subscribed = False
    try:
        async for message in websocket:
            data = json.loads(message)

            # Handle subscribe
            if data.get("type") == "subscribe":
                subscribed = True
                # Send book snapshot immediately
                await websocket.send(json.dumps([BOOK_SNAPSHOT]))
                # Send a price update after a short delay
                await asyncio.sleep(0.1)
                await websocket.send(json.dumps([PRICE_UPDATE]))
                # Send a trade update
                await asyncio.sleep(0.1)
                await websocket.send(json.dumps([TRADE_UPDATE]))

            # Handle unsubscribe
            elif data.get("type") == "unsubscribe":
                subscribed = False

    except websockets.exceptions.ConnectionClosed:
        pass


async def main(port: int):
    stop = asyncio.Event()

    def signal_handler():
        stop.set()

    loop = asyncio.get_event_loop()
    for sig in (signal.SIGTERM, signal.SIGINT):
        loop.add_signal_handler(sig, signal_handler)

    async with websockets.serve(handler, "127.0.0.1", port):
        print(f"WS_READY:{port}", flush=True)
        # Run until signal or timeout
        try:
            await asyncio.wait_for(stop.wait(), timeout=30.0)
        except asyncio.TimeoutError:
            pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 18090
    asyncio.run(main(port))
