cmake_minimum_required(VERSION 3.21)

project(low_latency_trading_engine
    VERSION 0.1.0
    LANGUAGES CXX
)

option(
    ENABLE_SANITIZERS
    "Enable AddressSanitizer and UndefinedBehaviorSanitizer"
    OFF
)

if(ENABLE_SANITIZERS)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -g
            -O1
        )
        add_link_options(
            -fsanitize=address,undefined
        )
    else()
        message(FATAL_ERROR "Sanitizers are not configured for this compiler")
    endif()
else()
    # Apply static linking only when sanitizers are OFF
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_link_options(-static-libgcc -static-libstdc++ -static)
    endif()
endif()


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Gtest setup
include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
)

if(MSVC)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
endif()

FetchContent_MakeAvailable(googletest)

# Reusable library setup
add_library(trading_core STATIC
    src/order_book.cpp
    src/simulator/command_parser.cpp
    src/matching_engine.cpp
    src/simulator/order_flow_generator.cpp
    src/simulator/simulation_runner.cpp
    src/simulator/trade_reporter.cpp
    src/simulator/order_book_reporter.cpp
)
target_include_directories(trading_core
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
        ${PROJECT_SOURCE_DIR}/include/simulator
)

# Main application setup
add_executable(trading_engine
    src/main.cpp
)

target_link_libraries(trading_engine
    PRIVATE trading_core
)

add_executable(simulation_benchmark
    benchmarks/simulation_benchmark.cpp
)

target_link_libraries(simulation_benchmark PRIVATE
    trading_core
)

# Testing setup
enable_testing()

# Executable test files
add_executable(order_book_tests
    test/order_book_tests.cpp
)
# Linking executable test files to library
target_link_libraries(order_book_tests
    PRIVATE
        trading_core
        GTest::gtest_main
)
include(GoogleTest)
gtest_discover_tests(
    order_book_tests
    PROPERTIES LABELS "unit"
)


add_executable(matching_engine_tests
    test/matching_engine_tests.cpp
)
target_link_libraries(matching_engine_tests
    PRIVATE
    trading_core
    GTest::gtest_main
)
include(GoogleTest)
gtest_discover_tests(
    matching_engine_tests
    PROPERTIES LABELS "integration"
)

add_executable(command_parser_tests
    test/command_parser_tests.cpp
)
target_link_libraries(command_parser_tests
    PRIVATE
    trading_core
    GTest::gtest_main
)
include(GoogleTest)
gtest_discover_tests(
    command_parser_tests
    PROPERTIES LABELS "unit"
)


add_executable(order_flow_generator_tests
    test/order_flow_generator_tests.cpp
)

target_link_libraries(order_flow_generator_tests
    PRIVATE
    trading_core
    GTest::gtest_main
)

gtest_discover_tests(
    order_flow_generator_tests
    PROPERTIES LABELS "unit"
)

add_executable(simulation_runner_tests
    test/simulation_runner_tests.cpp
)

target_link_libraries(simulation_runner_tests
    PRIVATE
    trading_core
    GTest::gtest_main
)
gtest_discover_tests(
    simulation_runner_tests
    PROPERTIES LABELS "integration"
)

add_executable(trade_reporter_tests
    test/trade_reporter_tests.cpp
)

target_link_libraries(trade_reporter_tests PRIVATE
    trading_core
    GTest::gtest_main
)

gtest_discover_tests(trade_reporter_tests
    PROPERTIES LABELS "reporting"
)

add_test(
    NAME ReportingCLI.EndToEnd
    COMMAND ${CMAKE_COMMAND}
        "-DENGINE=$<TARGET_FILE:trading_engine>"
        "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/reporting_cli"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/test/reporting_cli_test.cmake"
)

set_tests_properties(
    ReportingCLI.EndToEnd
    PROPERTIES
        LABELS "reporting"
        TIMEOUT 90
)

# Error functions for every compilation target
function(enable_project_warnings target_name)

    if(MSVC)
        target_compile_options(
            ${target_name}
            PRIVATE
            /W4
        )
    else()
        target_compile_options(
            ${target_name}
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()

endfunction()

# Calling error function for each target
enable_project_warnings(trading_core)
enable_project_warnings(trading_engine)
enable_project_warnings(order_book_tests)
enable_project_warnings(matching_engine_tests)
