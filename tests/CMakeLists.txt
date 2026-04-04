# Unit tests — Catch2
include(CTest)

set(TEST_LIBS
    polymarket
    Catch2::Catch2WithMain
    keccak
    secp256k1
    OpenSSL::SSL OpenSSL::Crypto
)

add_executable(test_crypto unit/test_crypto.cpp)
target_link_libraries(test_crypto PRIVATE ${TEST_LIBS})
add_test(NAME crypto COMMAND test_crypto)

add_executable(test_auth unit/test_auth.cpp)
target_link_libraries(test_auth PRIVATE ${TEST_LIBS})
add_test(NAME auth COMMAND test_auth)

add_executable(test_order unit/test_order.cpp)
target_link_libraries(test_order PRIVATE ${TEST_LIBS})
add_test(NAME order COMMAND test_order)

add_executable(test_error unit/test_error.cpp)
target_link_libraries(test_error PRIVATE ${TEST_LIBS})
add_test(NAME error COMMAND test_error)

add_executable(test_query_params unit/test_query_params.cpp)
target_link_libraries(test_query_params PRIVATE ${TEST_LIBS})
add_test(NAME query_params COMMAND test_query_params)

add_executable(test_json_parse unit/test_json_parse.cpp)
target_link_libraries(test_json_parse PRIVATE ${TEST_LIBS})
add_test(NAME json_parse COMMAND test_json_parse)

add_executable(test_containers unit/test_containers.cpp)
target_link_libraries(test_containers PRIVATE ${TEST_LIBS})
add_test(NAME containers COMMAND test_containers)

add_executable(test_config unit/test_config.cpp)
target_link_libraries(test_config PRIVATE ${TEST_LIBS})
add_test(NAME config COMMAND test_config)

add_executable(test_enums unit/test_enums.cpp)
target_link_libraries(test_enums PRIVATE ${TEST_LIBS})
add_test(NAME enums COMMAND test_enums)

add_executable(test_rtds unit/test_rtds.cpp)
target_link_libraries(test_rtds PRIVATE ${TEST_LIBS})
add_test(NAME rtds COMMAND test_rtds)

# Integration tests — require Python3 mock server
add_executable(test_api integration/test_api.cpp)
target_link_libraries(test_api PRIVATE ${TEST_LIBS} CURL::libcurl)
add_test(NAME api COMMAND test_api
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# WebSocket integration test — requires Python3 + websockets module
add_executable(test_ws integration/test_ws.cpp)
target_link_libraries(test_ws PRIVATE ${TEST_LIBS} CURL::libcurl)
add_test(NAME ws COMMAND test_ws
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

# Live API smoke tests — read-only, prod endpoints
# Skipped unless POLYMARKET_LIVE_TESTS=1
add_executable(test_live_api integration/test_live_api.cpp)
target_link_libraries(test_live_api PRIVATE ${TEST_LIBS} CURL::libcurl)
add_test(NAME live_api COMMAND test_live_api
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(live_api PROPERTIES
    LABELS "live"
    SKIP_RETURN_CODE 4)

