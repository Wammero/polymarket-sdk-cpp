# Examples — public API examples need no authentication.

set(EXAMPLES
    01_gamma_markets
    02_gamma_streaming
    03_clob_public
    04_data_api
    10_protocol_detection
)

foreach(example ${EXAMPLES})
    add_executable(${example} ${example}.cpp)
    target_link_libraries(${example} PRIVATE polymarket)
endforeach()

# Authenticated examples (need CLOB credentials)
add_executable(06_credentials 06_credentials.cpp)
target_link_libraries(06_credentials PRIVATE polymarket)

add_executable(07_order_placement 07_order_placement.cpp)
target_link_libraries(07_order_placement PRIVATE polymarket)

add_executable(09_clob_v2_order_placement 09_clob_v2_order_placement.cpp)
target_link_libraries(09_clob_v2_order_placement PRIVATE polymarket)

# WebSocket examples need POLYMARKET_USE_WS
if(POLYMARKET_ENABLE_WS)
    add_executable(05_websocket_market 05_websocket_market.cpp)
    target_link_libraries(05_websocket_market PRIVATE polymarket)

    add_executable(08_whale_tracker 08_whale_tracker.cpp)
    target_link_libraries(08_whale_tracker PRIVATE polymarket)
endif()
