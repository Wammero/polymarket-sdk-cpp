// Minimal compilation unit for polymarket static library.
// SDK is header-only except for ws_client.cpp (uSockets requires .cpp).
// This file ensures the static library target exists for linking.
namespace polymarket { namespace detail { void lib_anchor() {} } }
