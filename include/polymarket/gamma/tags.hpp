#pragma once

// Well-known Polymarket tag IDs.
// Verified against live API (2026-03-29).
// Use with MarketsFilter::tag_id / EventsFilter::tag_id.
//
// Usage:
//   f.tag_id = tags::Sports;

namespace polymarket::tags {

// --- Sports ---
constexpr auto Sports       = "1";
constexpr auto Soccer       = "100350";
constexpr auto Basketball   = "28";
constexpr auto NBA          = "745";
constexpr auto NFL          = "450";
constexpr auto NHL          = "899";
constexpr auto Hockey       = "100088";

// --- Politics ---
constexpr auto Politics     = "2";
constexpr auto Elections    = "144";
constexpr auto USElection   = "1101";
constexpr auto Trump        = "126";
constexpr auto Geopolitics  = "100265";

// --- Tech & Crypto ---
constexpr auto Crypto       = "21";
constexpr auto Bitcoin      = "235";
constexpr auto AI           = "439";
constexpr auto Tech         = "1401";

// --- Business & Finance ---
constexpr auto Finance      = "120";
constexpr auto Business     = "107";
constexpr auto Economy      = "100328";

// --- Culture ---
constexpr auto Culture      = "596";
constexpr auto Music        = "100";
constexpr auto ElonMusk     = "282";

} // namespace polymarket::tags
