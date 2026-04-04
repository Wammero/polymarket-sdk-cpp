# Getting Started

## Installation

### Option 1: CMake FetchContent (recommended)

Add to your `CMakeLists.txt`:

```cmake
include(FetchContent)
FetchContent_Declare(polymarket
    GIT_REPOSITORY https://github.com/Wammero/polymarket-sdk-cpp.git
    GIT_TAG main
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(polymarket)

target_link_libraries(your_app PRIVATE polymarket)
```

All dependencies are pulled automatically. No manual installs.

### Option 2: Clone and build

```bash
git clone https://github.com/Wammero/polymarket-sdk-cpp.git
cd polymarket-sdk-cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### System requirements

- C++23 compiler (GCC 13+, Clang 17+)
- CMake 3.21+
- OpenSSL (libssl-dev)
- libcurl (libcurl4-openssl-dev)

## Your first program

```cpp
#include <polymarket/gamma/gamma_client.hpp>
#include <cstdio>

using namespace polymarket;

int main() {
    GammaClient gamma;

    MarketsFilter f;
    f.limit = 5;
    f.active = true;
    f.order = "volume";
    f.ascending = false;

    auto result = gamma.get_markets(f);
    if (!result) {
        printf("Error: %s\n", result.error().message().c_str());
        return 1;
    }

    for (auto& m : result->data) {
        printf("%.*s — $%.0f volume\n",
            (int)m.question.size(), m.question.data(), m.volume_num);
    }
}
```

Compile:
```bash
g++ -std=c++23 -O2 -I include \
    -I build/_deps/glaze-src/include \
    -I build/_deps/simdjson-src/include \
    -I build/_deps/unordered_dense-src/include \
    my_app.cpp -L build -lpolymarket \
    -lsimdjson -lssl -lcrypto -lcurl -lz -lpthread \
    -o my_app
```

Or use CMake FetchContent (see above) — much simpler.

## Error handling

Every SDK method returns `Result<T>` which is `std::expected<T, Error>`.

```cpp
auto result = clob.book(token_id);

if (result) {
    // Success — access the value
    auto& book = *result;
    printf("Bids: %zu\n", book.bids.size());
} else {
    // Error — inspect what went wrong
    auto& err = result.error();
    printf("Error: %s\n", err.message().c_str());

    if (err.is_status())     printf("HTTP %d\n", err.status_code());
    if (err.is_rate_limited()) printf("Rate limited, retry later\n");
    if (err.is_retryable())  printf("Transient error, safe to retry\n");
}
```

## Examples

The `examples/` directory has 8 runnable programs covering all APIs. After building:

```bash
./build/examples/01_gamma_markets      # market data — no auth needed
./build/examples/03_clob_public        # orderbook, prices — no auth needed
./build/examples/06_credentials        # derive API key (needs POLYMARKET_PRIVATE_KEY)
./build/examples/07_order_placement    # place orders (needs credentials)
```

## Next steps

- [Gamma API](gamma-api.md) — Browse markets and events
- [CLOB API](clob-api.md) — Orderbooks, prices, trading
- [Data API](data-api.md) — Positions, trades, leaderboard
- [WebSocket](websocket.md) — Real-time orderbook streaming
- [RTDS](rtds.md) — Live trade feed, whale tracking
- [Authentication](auth.md) — API keys and order signing
- [RFQ](rfq.md) — Request-for-Quote OTC trading
