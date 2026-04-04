// Example 01: Gamma API — events, markets, pagination, tags, search.
//
// Gamma is the public market data API. No authentication needed.
// Run: ./01_gamma_markets

#include <polymarket/gamma/gamma_client.hpp>
#include <cstdio>
#include <cmath>

using namespace polymarket;

// Print all fields of a GammaEvent (NaN = absent, empty = absent)
static void print_event(const GammaEvent& e) {
    printf("  id:           %.*s\n", (int)e.id.size(),         e.id.data());
    printf("  slug:         %.*s\n", (int)e.slug.size(),       e.slug.data());
    printf("  title:        %.*s\n", (int)e.title.size(),      e.title.data());
    printf("  ticker:       %.*s\n", (int)e.ticker.size(),     e.ticker.data());
    printf("  start_date:   %.*s\n", (int)e.start_date.size(), e.start_date.data());
    printf("  end_date:     %.*s\n", (int)e.end_date.size(),   e.end_date.data());
    printf("  volume:       $%.0f\n", e.volume);
    printf("  liquidity:    $%.0f\n", e.liquidity);
    if (!std::isnan(e.volume_24hr))    printf("  volume_24hr:  $%.0f\n", e.volume_24hr);
    if (!std::isnan(e.open_interest))  printf("  open_interest:$%.0f\n", e.open_interest);
    printf("  active:       %s\n", e.flag(GammaEvent::F_ACTIVE)   ? "yes" : "no");
    printf("  closed:       %s\n", e.flag(GammaEvent::F_CLOSED)   ? "yes" : "no");
    printf("  featured:     %s\n", e.flag(GammaEvent::F_FEATURED) ? "yes" : "no");
    printf("  neg_risk:     %s\n", e.flag(GammaEvent::F_NEG_RISK) ? "yes" : "no");
    if (!e.category.empty())
        printf("  category:     %.*s\n", (int)e.category.size(), e.category.data());
    printf("  markets (%zu):\n", e.markets.size());
    for (auto& m : e.markets)
        printf("    [%.*s] %.*s\n",
            (int)m.id.size(), m.id.data(),
            (int)m.question.size(), m.question.data());
}

// Print all fields of a GammaMarket
static void print_market(const GammaMarket& m) {
    printf("  id:               %.*s\n",  (int)m.id.size(),       m.id.data());
    printf("  slug:             %.*s\n",  (int)m.slug.size(),     m.slug.data());
    printf("  question:         %.*s\n",  (int)m.question.size(), m.question.data());
    printf("  condition_id:     %s\n",    m.condition_id.c_str());
    printf("  outcomes:         %.*s\n",  (int)m.outcomes.size(), m.outcomes.data());
    printf("  outcome_prices:   %.*s\n",  (int)m.outcome_prices.size(), m.outcome_prices.data());
    printf("  clob_token_ids:   %.*s\n",  (int)m.clob_token_ids.size(), m.clob_token_ids.data());
    printf("  volume:           $%.0f\n", m.volume_num);
    printf("  liquidity:        $%.0f\n", m.liquidity_num);
    if (!std::isnan(m.volume_24hr))        printf("  volume_24hr:      $%.0f\n",  m.volume_24hr);
    if (!std::isnan(m.best_bid))           printf("  best_bid:         %.4f\n",   m.best_bid);
    if (!std::isnan(m.best_ask))           printf("  best_ask:         %.4f\n",   m.best_ask);
    if (!std::isnan(m.last_trade_price))   printf("  last_trade_price: %.4f\n",   m.last_trade_price);
    if (!std::isnan(m.spread))             printf("  spread:           %.4f\n",   m.spread);
    printf("  tick_size:        %.4f\n",  m.order_price_min_tick_size);
    printf("  min_order_size:   %.0f\n",  m.order_min_size);
    printf("  active:           %s\n", m.active()            ? "yes" : "no");
    printf("  closed:           %s\n", m.closed()            ? "yes" : "no");
    printf("  accepting_orders: %s\n", m.accepting_orders()  ? "yes" : "no");
    printf("  neg_risk:         %s\n", m.neg_risk()          ? "yes" : "no");
    printf("  enable_ob:        %s\n", m.enable_order_book() ? "yes" : "no");
    if (!m.end_date.empty())
        printf("  end_date:         %.*s\n", (int)m.end_date.size(), m.end_date.data());
    if (!m.sports_market_type.empty())
        printf("  sports_market_type: %.*s\n", (int)m.sports_market_type.size(), m.sports_market_type.data());
}

int main() {
    GammaClient gamma;

    // ── 1. Single event by slug — all fields ──────────────────────────────
    printf("=== Single event (get_event_by_slug) ===\n");
    {
        auto r = gamma.get_event_by_slug("super-bowl-lix");
        if (!r)
            printf("Error: %s\n", r.error().message().c_str());
        else
            print_event(r->data);
    }

    // ── 2. Single market by slug — all fields ─────────────────────────────
    printf("\n=== Single market (get_market_by_slug) ===\n");
    {
        auto r = gamma.get_market_by_slug("super-bowl-lix-winner");
        if (!r)
            printf("Error: %s\n", r.error().message().c_str());
        else
            print_market(r->data);
    }

    // ── 3. List: top 5 active events by volume ────────────────────────────
    printf("\n=== Top 5 active events ===\n");
    {
        EventsFilter f;
        f.limit     = 5;
        f.active    = true;
        f.closed    = false;
        f.order.push_back("volume");
        f.ascending = false;

        auto r = gamma.get_events(f);
        if (!r) {
            printf("Error: %s\n", r.error().message().c_str());
        } else {
            for (auto& e : r->data)
                printf("  $%-10.0f  %.*s\n",
                    e.volume,
                    (int)e.title.size(), e.title.data());
        }
    }

    // ── 4. Pagination with offset ─────────────────────────────────────────
    printf("\n=== Pagination (limit=2, then offset=2) ===\n");
    {
        EventsFilter f;
        f.active    = true;
        f.closed    = false;
        f.order.push_back("volume");
        f.ascending = false;
        f.limit     = 2;

        auto page1 = gamma.get_events(f);
        if (page1) {
            printf("  Page 1:\n");
            for (auto& e : page1->data)
                printf("    %.*s\n", (int)e.title.size(), e.title.data());
        }

        f.offset = 2;
        auto page2 = gamma.get_events(f);
        if (page2) {
            printf("  Page 2:\n");
            for (auto& e : page2->data)
                printf("    %.*s\n", (int)e.title.size(), e.title.data());
        }
    }

    // ── 5. Batch fetch by slugs in one request ────────────────────────────
    printf("\n=== Batch fetch (get_events_by_slugs) ===\n");
    {
        auto r = gamma.get_events_by_slugs({"super-bowl-lix", "nba-champion-2025"});
        if (r) {
            for (auto& e : r->data)
                printf("  %.*s — $%.0f volume\n",
                    (int)e.title.size(), e.title.data(), e.volume);
        }
    }

    // ── 6. Tags ───────────────────────────────────────────────────────────
    printf("\n=== Tags ===\n");
    {
        TagsFilter f; f.limit = 5;
        auto r = gamma.get_tags(f);
        if (r) {
            for (auto& t : r->data)
                printf("  [%d] %.*s  (slug: %.*s)\n",
                    t.id,
                    (int)t.label.size(), t.label.data(),
                    (int)t.slug.size(),  t.slug.data());
        }
    }

    // ── 7. Sports market types ────────────────────────────────────────────
    printf("\n=== Sports market types ===\n");
    {
        auto r = gamma.get_sports_market_types();
        if (r) printf("%s\n", r->c_str());
    }

    printf("\nDone.\n");
    return 0;
}
