cmake_minimum_required(VERSION 3.21)
project(odds VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

find_package(Threads REQUIRED)

# Keep the checked-in public header aligned with project(VERSION).
set(_odds_version_header "${CMAKE_CURRENT_SOURCE_DIR}/include/odds/version.hpp")
file(READ "${_odds_version_header}" _odds_version_hpp)
foreach(_odds_define IN ITEMS
    "#define ODDS_VERSION_MAJOR ${PROJECT_VERSION_MAJOR}"
    "#define ODDS_VERSION_MINOR ${PROJECT_VERSION_MINOR}"
    "#define ODDS_VERSION_PATCH ${PROJECT_VERSION_PATCH}"
    "#define ODDS_VERSION \"${PROJECT_VERSION}\""
)
    string(FIND "${_odds_version_hpp}" "${_odds_define}" _odds_define_pos)
    if(_odds_define_pos EQUAL -1)
        message(FATAL_ERROR
            "${_odds_version_header} is missing '${_odds_define}'. "
            "Keep it in sync with project(odds VERSION ${PROJECT_VERSION}).")
    endif()
endforeach()

add_library(odds INTERFACE)
add_library(odds::odds ALIAS odds)
target_include_directories(odds INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(odds INTERFACE cxx_std_20)
target_link_libraries(odds INTERFACE Threads::Threads)

function(odds_enable_warnings target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

option(ODDS_BUILD_TESTS "Build odds tests" ${PROJECT_IS_TOP_LEVEL})
option(ODDS_BUILD_BENCHMARKS "Build odds benchmarks" ${PROJECT_IS_TOP_LEVEL})

if(ODDS_BUILD_TESTS)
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

    add_executable(odds_uint64_query_test tests/uint64_query_test.cpp)
    target_link_libraries(odds_uint64_query_test PRIVATE odds)
    target_include_directories(odds_uint64_query_test PRIVATE tests)
    odds_enable_warnings(odds_uint64_query_test)

    add_executable(odds_uint64_mutate_test tests/uint64_mutate_test.cpp)
    target_link_libraries(odds_uint64_mutate_test PRIVATE odds)
    target_include_directories(odds_uint64_mutate_test PRIVATE tests)
    odds_enable_warnings(odds_uint64_mutate_test)

    add_executable(odds_error_test tests/error_test.cpp)
    target_link_libraries(odds_error_test PRIVATE odds)
    target_include_directories(odds_error_test PRIVATE tests)
    odds_enable_warnings(odds_error_test)

    add_executable(odds_hash_index_test tests/hash_index_test.cpp)
    target_link_libraries(odds_hash_index_test PRIVATE odds)
    target_include_directories(odds_hash_index_test PRIVATE tests)
    odds_enable_warnings(odds_hash_index_test)

    add_executable(odds_bigint_arith_test tests/bigint_arith_test.cpp)
    target_link_libraries(odds_bigint_arith_test PRIVATE odds)
    target_include_directories(odds_bigint_arith_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_arith_test)

    add_executable(odds_float64_odds_test tests/float64_odds_test.cpp)
    target_link_libraries(odds_float64_odds_test PRIVATE odds)
    target_include_directories(odds_float64_odds_test PRIVATE tests)
    odds_enable_warnings(odds_float64_odds_test)

    add_executable(odds_float64_add_test tests/float64_add_test.cpp)
    target_link_libraries(odds_float64_add_test PRIVATE odds)
    target_include_directories(odds_float64_add_test PRIVATE tests)
    odds_enable_warnings(odds_float64_add_test)

    add_executable(odds_float64_entry_test tests/float64_entry_test.cpp)
    target_link_libraries(odds_float64_entry_test PRIVATE odds)
    target_include_directories(odds_float64_entry_test PRIVATE tests)
    odds_enable_warnings(odds_float64_entry_test)

    add_executable(odds_float64_query_test tests/float64_query_test.cpp)
    target_link_libraries(odds_float64_query_test PRIVATE odds)
    target_include_directories(odds_float64_query_test PRIVATE tests)
    odds_enable_warnings(odds_float64_query_test)

    add_executable(odds_float64_mutate_test tests/float64_mutate_test.cpp)
    target_link_libraries(odds_float64_mutate_test PRIVATE odds)
    target_include_directories(odds_float64_mutate_test PRIVATE tests)
    odds_enable_warnings(odds_float64_mutate_test)

    add_executable(odds_bigint_odds_test tests/bigint_odds_test.cpp)
    target_link_libraries(odds_bigint_odds_test PRIVATE odds)
    target_include_directories(odds_bigint_odds_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_odds_test)

    add_executable(odds_bigint_add_test tests/bigint_add_test.cpp)
    target_link_libraries(odds_bigint_add_test PRIVATE odds)
    target_include_directories(odds_bigint_add_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_add_test)

    add_executable(odds_bigint_entry_test tests/bigint_entry_test.cpp)
    target_link_libraries(odds_bigint_entry_test PRIVATE odds)
    target_include_directories(odds_bigint_entry_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_entry_test)

    add_executable(odds_bigint_query_test tests/bigint_query_test.cpp)
    target_link_libraries(odds_bigint_query_test PRIVATE odds)
    target_include_directories(odds_bigint_query_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_query_test)

    add_executable(odds_bigint_mutate_test tests/bigint_mutate_test.cpp)
    target_link_libraries(odds_bigint_mutate_test PRIVATE odds)
    target_include_directories(odds_bigint_mutate_test PRIVATE tests)
    odds_enable_warnings(odds_bigint_mutate_test)

    add_executable(odds_long_double_odds_test tests/long_double_odds_test.cpp)
    target_link_libraries(odds_long_double_odds_test PRIVATE odds)
    target_include_directories(odds_long_double_odds_test PRIVATE tests)
    odds_enable_warnings(odds_long_double_odds_test)

    add_executable(odds_long_double_add_test tests/long_double_add_test.cpp)
    target_link_libraries(odds_long_double_add_test PRIVATE odds)
    target_include_directories(odds_long_double_add_test PRIVATE tests)
    odds_enable_warnings(odds_long_double_add_test)

    add_executable(odds_long_double_entry_test tests/long_double_entry_test.cpp)
    target_link_libraries(odds_long_double_entry_test PRIVATE odds)
    target_include_directories(odds_long_double_entry_test PRIVATE tests)
    odds_enable_warnings(odds_long_double_entry_test)

    add_executable(odds_long_double_query_test tests/long_double_query_test.cpp)
    target_link_libraries(odds_long_double_query_test PRIVATE odds)
    target_include_directories(odds_long_double_query_test PRIVATE tests)
    odds_enable_warnings(odds_long_double_query_test)

    add_executable(odds_long_double_mutate_test tests/long_double_mutate_test.cpp)
    target_link_libraries(odds_long_double_mutate_test PRIVATE odds)
    target_include_directories(odds_long_double_mutate_test PRIVATE tests)
    odds_enable_warnings(odds_long_double_mutate_test)

    enable_testing()
    add_test(NAME odds_shape_check COMMAND odds_shape_check)
    add_test(NAME odds_uint64_add_test COMMAND odds_uint64_add_test)
    add_test(NAME odds_uint64_entry_test COMMAND odds_uint64_entry_test)
    add_test(NAME odds_uint64_odds_test COMMAND odds_uint64_odds_test)
    add_test(NAME odds_uint64_introspection_test COMMAND odds_uint64_introspection_test)
    add_test(NAME odds_uint64_ops_test COMMAND odds_uint64_ops_test)
    add_test(NAME odds_uint64_query_test COMMAND odds_uint64_query_test)
    add_test(NAME odds_uint64_mutate_test COMMAND odds_uint64_mutate_test)
    add_test(NAME odds_error_test COMMAND odds_error_test)
    add_test(NAME odds_hash_index_test COMMAND odds_hash_index_test)
    add_test(NAME odds_bigint_arith_test COMMAND odds_bigint_arith_test)
    add_test(NAME odds_float64_odds_test COMMAND odds_float64_odds_test)
    add_test(NAME odds_float64_add_test COMMAND odds_float64_add_test)
    add_test(NAME odds_float64_entry_test COMMAND odds_float64_entry_test)
    add_test(NAME odds_float64_query_test COMMAND odds_float64_query_test)
    add_test(NAME odds_float64_mutate_test COMMAND odds_float64_mutate_test)
    add_test(NAME odds_bigint_odds_test COMMAND odds_bigint_odds_test)
    add_test(NAME odds_bigint_add_test COMMAND odds_bigint_add_test)
    add_test(NAME odds_bigint_entry_test COMMAND odds_bigint_entry_test)
    add_test(NAME odds_bigint_query_test COMMAND odds_bigint_query_test)
    add_test(NAME odds_bigint_mutate_test COMMAND odds_bigint_mutate_test)
    add_test(NAME odds_long_double_odds_test COMMAND odds_long_double_odds_test)
    add_test(NAME odds_long_double_add_test COMMAND odds_long_double_add_test)
    add_test(NAME odds_long_double_entry_test COMMAND odds_long_double_entry_test)
    add_test(NAME odds_long_double_query_test COMMAND odds_long_double_query_test)
    add_test(NAME odds_long_double_mutate_test COMMAND odds_long_double_mutate_test)
endif()

if(ODDS_BUILD_BENCHMARKS)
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
endif()

install(TARGETS odds
    EXPORT oddsTargets
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/odds
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.hpp"
)
install(EXPORT oddsTargets
    FILE oddsTargets.cmake
    NAMESPACE odds::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/odds
)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/oddsConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/oddsConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/odds
)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/oddsConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/oddsConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/oddsConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/odds
)
