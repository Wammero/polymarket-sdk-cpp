#pragma once

#include <polymarket/core/fixed_str.hpp>

namespace polymarket {

// Re-export from core/fixed_str.hpp:
//   Address    = FixedStr<42>   — "0x" + 40 hex
//   Signature  = FixedStr<132>  — "0x" + 130 hex
//   HexHash    = FixedStr<66>   — "0x" + 64 hex
//   Uint256Str = FixedStr<78>   — uint256 decimal
//   TokenId    = std::string    — variable length

} // namespace polymarket
