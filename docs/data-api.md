# Data API

Historical and aggregated data — positions, trades, leaderboard. No authentication needed.

```cpp
#include <polymarket/data/data_client.hpp>
using namespace polymarket;

DataClient data;
```

## Leaderboard

```cpp
// Top 10 traders
auto lb = data.leaderboard(10);

for (auto& entry : *lb) {
    printf("#%s  %s  vol=$%.0f  pnl=$%.0f\n",
        entry.rank.c_str(),
        entry.proxyWallet.substr(0, 10).c_str(),
        entry.vol, entry.pnl);
}

// PnL for a specific wallet (all time)
auto wallet_lb = data.leaderboard({}, {}, wallet_address, "ALL");
if (wallet_lb && !wallet_lb->empty())
    printf("PnL: $%.2f  Vol: $%.0f\n", (*wallet_lb)[0].pnl, (*wallet_lb)[0].vol);
```

## Trades

```cpp
// All recent trades
auto trades = data.trades({}, {}, {}, 10);

// Trades for specific market
auto trades = data.trades({}, condition_id, {}, 10);

// Trades by user
auto trades = data.trades(wallet_address, {}, {}, 10);

for (auto& t : *trades) {
    printf("%s %s %.2f @ %.4f\n",
        t.side.c_str(), t.proxyWallet.substr(0,10).c_str(), t.size, t.price);
}
```

## Positions

```cpp
auto positions = data.positions(wallet_address, {}, 10);

for (auto& p : *positions) {
    printf("Size: %.2f  PnL: $%.2f  %s\n",
        p.size, p.cashPnl, p.title.value_or("?").c_str());
}
```

## Other endpoints

```cpp
auto closed  = data.closed_positions(wallet, 10);   // closed positions
auto activity = data.activity(wallet, 10);           // deposit/withdraw/trade history
auto holders  = data.holders(condition_id, 0, 10);   // token holders
auto oi       = data.open_interest(condition_id);     // open interest
auto traded   = data.traded(wallet);                  // number of markets traded
auto value    = data.value(wallet);                   // portfolio value over time
auto health   = data.health();                        // API health check
```

## Builder endpoints

```cpp
auto lb = data.builder_leaderboard(10);  // builder leaderboard
auto vol = data.builder_volume(builder_address);  // builder volume history
```
