include(FetchContent)

set(FETCHCONTENT_QUIET ON)

# ============================================================
# Stub CMakeLists for projects that don't ship one
# ============================================================
set(_STUB_CMAKELISTS "${CMAKE_CURRENT_BINARY_DIR}/_stub/CMakeLists.txt")
file(WRITE "${_STUB_CMAKELISTS}" "cmake_minimum_required(VERSION 3.21)\nproject(_stub NONE)\n")

# --- simdjson (JSON parsing, ~3 GB/s SIMD) ---
FetchContent_Declare(simdjson
    GIT_REPOSITORY https://github.com/simdjson/simdjson.git
    GIT_TAG        v3.12.2
    GIT_SHALLOW    TRUE
)


# --- secp256k1 (ECDSA, bitcoin-core) ---
set(SECP256K1_ENABLE_MODULE_RECOVERY ON CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_EXHAUSTIVE_TESTS OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_BENCHMARK OFF CACHE BOOL "" FORCE)
set(SECP256K1_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(secp256k1
    GIT_REPOSITORY https://github.com/bitcoin-core/secp256k1.git
    GIT_TAG        v0.6.0
    GIT_SHALLOW    TRUE
)

# --- ethash (Keccak-256, chfast — 20-49% faster than XKCP generic C) ---
set(ETHASH_BUILD_ETHASH OFF CACHE BOOL "" FORCE)
set(ETHASH_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ETHASH_BUILD_BENCH OFF CACHE BOOL "" FORCE)
FetchContent_Declare(ethash
    GIT_REPOSITORY  https://github.com/chfast/ethash.git
    GIT_TAG         v1.0.1
    GIT_SHALLOW     TRUE
)

# --- mimalloc (global allocator) ---
set(MI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MI_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(MI_BUILD_OBJECT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(mimalloc
    GIT_REPOSITORY https://github.com/microsoft/mimalloc.git
    GIT_TAG        v2.1.7
    GIT_SHALLOW    TRUE
)

# --- ankerl::unordered_dense (fast hash map, header-only) ---
FetchContent_Declare(unordered_dense
    GIT_REPOSITORY https://github.com/martinus/unordered_dense.git
    GIT_TAG        v4.5.0
    GIT_SHALLOW    TRUE
)


# --- nanobench (benchmarks, header-only) ---
FetchContent_Declare(nanobench
    GIT_REPOSITORY https://github.com/martinus/nanobench.git
    GIT_TAG        v4.3.11
    GIT_SHALLOW    TRUE
)

# --- Catch2 (testing) ---
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
    GIT_SHALLOW    TRUE
)

# --- uSockets (epoll/kqueue + TLS, fastest socket I/O) ---
# Patch: fix SSL client handshake — upstream closes socket when leftover input
# exists during handshake (SSL_read returns WANT_WRITE but input remains).
# Fix: only close on leftover data AFTER handshake is complete.
set(_USOCKETS_PATCH_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/_usockets_patch.sh")
file(WRITE "${_USOCKETS_PATCH_SCRIPT}"
"#!/bin/sh\nF=\"$1/src/crypto/openssl.c\"\nsed 's/if (loop_ssl_data->ssl_read_input_length) {/if (loop_ssl_data->ssl_read_input_length \\&\\& SSL_is_init_finished(s->ssl)) {/' \"$F\" > \"$F.tmp\" && mv \"$F.tmp\" \"$F\"\n"
)

FetchContent_Declare(usockets
    GIT_REPOSITORY  https://github.com/uNetworking/uSockets.git
    GIT_TAG         v0.8.8
    GIT_SHALLOW     TRUE
    GIT_SUBMODULES  ""
    PATCH_COMMAND   ${CMAKE_COMMAND} -E copy_if_different ${_STUB_CMAKELISTS} <SOURCE_DIR>/CMakeLists.txt
        COMMAND sh ${_USOCKETS_PATCH_SCRIPT} <SOURCE_DIR>
)

# ============================================================
# Download & configure
# ============================================================

FetchContent_MakeAvailable(simdjson secp256k1 unordered_dense ethash)

if(POLYMARKET_ENABLE_MIMALLOC)
    FetchContent_MakeAvailable(mimalloc)
endif()

if(POLYMARKET_BUILD_TESTS)
    FetchContent_MakeAvailable(Catch2)
endif()

if(POLYMARKET_BUILD_BENCH)
    FetchContent_MakeAvailable(nanobench)
endif()

    # ethash keccak is built by FetchContent_MakeAvailable above

# ============================================================
# uSockets — epoll/kqueue raw socket I/O for custom WS client
# ============================================================
if(POLYMARKET_ENABLE_WS)
    FetchContent_MakeAvailable(usockets)

    add_library(uSockets STATIC
        ${usockets_SOURCE_DIR}/src/bsd.c
        ${usockets_SOURCE_DIR}/src/context.c
        ${usockets_SOURCE_DIR}/src/loop.c
        ${usockets_SOURCE_DIR}/src/socket.c
        ${usockets_SOURCE_DIR}/src/eventing/epoll_kqueue.c
        ${usockets_SOURCE_DIR}/src/crypto/openssl.c
        ${usockets_SOURCE_DIR}/src/crypto/sni_tree.cpp
    )
    target_include_directories(uSockets PUBLIC ${usockets_SOURCE_DIR}/src)
    target_link_libraries(uSockets PUBLIC OpenSSL::SSL OpenSSL::Crypto)
    target_compile_definitions(uSockets PRIVATE LIBUS_USE_OPENSSL)
    set_target_properties(uSockets PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

# --- Glaze (ultra-fast compile-time JSON, header-only) ---
FetchContent_Declare(glaze
    GIT_REPOSITORY https://github.com/stephenberry/glaze.git
    GIT_TAG        v5.1.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(glaze)
