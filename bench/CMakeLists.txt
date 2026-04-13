find_path(NANOBENCH_INCLUDE_DIR NAMES nanobench.h PATHS ${nanobench_SOURCE_DIR}/src/include)

add_executable(bench_json bench_json.cpp)
target_link_libraries(bench_json PRIVATE polymarket simdjson)
target_include_directories(bench_json PRIVATE ${NANOBENCH_INCLUDE_DIR})

add_executable(bench_clob bench_clob.cpp)
target_link_libraries(bench_clob PRIVATE polymarket glaze::glaze)
target_include_directories(bench_clob PRIVATE ${NANOBENCH_INCLUDE_DIR})

add_executable(bench_glaze bench_glaze.cpp)
target_link_libraries(bench_glaze PRIVATE polymarket glaze::glaze)
target_include_directories(bench_glaze PRIVATE ${NANOBENCH_INCLUDE_DIR})

add_executable(bench_gamma_glaze bench_gamma_glaze.cpp)
target_link_libraries(bench_gamma_glaze PRIVATE polymarket glaze::glaze)
target_include_directories(bench_gamma_glaze PRIVATE ${NANOBENCH_INCLUDE_DIR})

add_executable(bench_ws_parse bench_ws_parse.cpp)
target_link_libraries(bench_ws_parse PRIVATE polymarket glaze::glaze simdjson)
target_include_directories(bench_ws_parse PRIVATE ${NANOBENCH_INCLUDE_DIR})
