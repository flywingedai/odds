cmake_minimum_required(VERSION 3.20)
project(odds LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(odds INTERFACE)
add_library(odds::odds ALIAS odds)
target_include_directories(odds INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_features(odds INTERFACE cxx_std_20)

function(odds_enable_warnings target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_executable(odds_shape_check src/shape_check.cpp)
target_link_libraries(odds_shape_check PRIVATE odds)
odds_enable_warnings(odds_shape_check)

add_executable(odds_uint64_add_test tests/uint64_add_test.cpp)
target_link_libraries(odds_uint64_add_test PRIVATE odds)
target_include_directories(odds_uint64_add_test PRIVATE tests)
odds_enable_warnings(odds_uint64_add_test)

add_executable(odds_uint64_entry_test tests/uint64_entry_test.cpp)
target_link_libraries(odds_uint64_entry_test PRIVATE odds)
target_include_directories(odds_uint64_entry_test PRIVATE tests)
odds_enable_warnings(odds_uint64_entry_test)

add_executable(odds_uint64_odds_test tests/uint64_odds_test.cpp)
target_link_libraries(odds_uint64_odds_test PRIVATE odds)
target_include_directories(odds_uint64_odds_test PRIVATE tests)
odds_enable_warnings(odds_uint64_odds_test)

add_executable(odds_uint64_introspection_test tests/uint64_introspection_test.cpp)
target_link_libraries(odds_uint64_introspection_test PRIVATE odds)
target_include_directories(odds_uint64_introspection_test PRIVATE tests)
odds_enable_warnings(odds_uint64_introspection_test)

add_executable(odds_uint64_ops_test tests/uint64_ops_test.cpp)
target_link_libraries(odds_uint64_ops_test PRIVATE odds)
target_include_directories(odds_uint64_ops_test PRIVATE tests)
odds_enable_warnings(odds_uint64_ops_test)

add_executable(odds_uint64_bench benchmarks/uint64_bench.cpp)
target_link_libraries(odds_uint64_bench PRIVATE odds)
target_compile_options(odds_uint64_bench PRIVATE -O3 -DNDEBUG)
odds_enable_warnings(odds_uint64_bench)

add_executable(odds_float64_bench benchmarks/float64_bench.cpp)
target_link_libraries(odds_float64_bench PRIVATE odds)
target_compile_options(odds_float64_bench PRIVATE -O3 -DNDEBUG)
odds_enable_warnings(odds_float64_bench)

add_executable(odds_bigint_bench benchmarks/bigint_bench.cpp)
target_link_libraries(odds_bigint_bench PRIVATE odds)
target_compile_options(odds_bigint_bench PRIVATE -O3 -DNDEBUG)
odds_enable_warnings(odds_bigint_bench)

add_executable(odds_long_double_bench benchmarks/long_double_bench.cpp)
target_link_libraries(odds_long_double_bench PRIVATE odds)
target_compile_options(odds_long_double_bench PRIVATE -O3 -DNDEBUG)
odds_enable_warnings(odds_long_double_bench)

add_executable(odds_float64_odds_test tests/float64_odds_test.cpp)
target_link_libraries(odds_float64_odds_test PRIVATE odds)
target_include_directories(odds_float64_odds_test PRIVATE tests)
odds_enable_warnings(odds_float64_odds_test)

add_executable(odds_bigint_odds_test tests/bigint_odds_test.cpp)
target_link_libraries(odds_bigint_odds_test PRIVATE odds)
target_include_directories(odds_bigint_odds_test PRIVATE tests)
odds_enable_warnings(odds_bigint_odds_test)

add_executable(odds_long_double_odds_test tests/long_double_odds_test.cpp)
target_link_libraries(odds_long_double_odds_test PRIVATE odds)
target_include_directories(odds_long_double_odds_test PRIVATE tests)
odds_enable_warnings(odds_long_double_odds_test)

enable_testing()
add_test(NAME odds_shape_check COMMAND odds_shape_check)
add_test(NAME odds_uint64_add_test COMMAND odds_uint64_add_test)
add_test(NAME odds_uint64_entry_test COMMAND odds_uint64_entry_test)
add_test(NAME odds_uint64_odds_test COMMAND odds_uint64_odds_test)
add_test(NAME odds_uint64_introspection_test COMMAND odds_uint64_introspection_test)
add_test(NAME odds_uint64_ops_test COMMAND odds_uint64_ops_test)
add_test(NAME odds_float64_odds_test COMMAND odds_float64_odds_test)
add_test(NAME odds_bigint_odds_test COMMAND odds_bigint_odds_test)
add_test(NAME odds_long_double_odds_test COMMAND odds_long_double_odds_test)
