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
    src/simulator/csv_parser.cpp
    src/simulator/replay_runner.cpp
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

add_executable(phase4_tests test/phase4_tests.cpp)

target_link_libraries(phase4_tests PRIVATE
    trading_core
    GTest::gtest_main
)

target_compile_features(phase4_tests PRIVATE cxx_std_20)

target_include_directories(phase4_tests PRIVATE
    include
    include/simulator
)

target_compile_definitions(phase4_tests PRIVATE
    "PHASE4_REPLAY_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/data/replay\""
)

include(GoogleTest)

gtest_discover_tests(phase4_tests
    TEST_PREFIX "Phase4."
    PROPERTIES LABELS "phase4" TIMEOUT 30
)

set(phase4_source
    "${CMAKE_CURRENT_SOURCE_DIR}/test/phase4_tests.cpp")

set_property(DIRECTORY APPEND PROPERTY
    CMAKE_CONFIGURE_DEPENDS "${phase4_source}")

file(READ "${phase4_source}" phase4_content)

foreach(kind IN ITEMS reporting book replay)

    set(marker "/* PHASE4_CLI_${kind}_BEGIN")

    string(FIND "${phase4_content}" "${marker}" start)
    string(FIND "${phase4_content}"
        "PHASE4_CLI_${kind}_END */" end)

    if(start LESS 0 OR end LESS 0 OR end LESS start)
        message(FATAL_ERROR "Missing CLI test: ${kind}")
    endif()

    string(LENGTH "${marker}" marker_length)
    math(EXPR start "${start} + ${marker_length}")
    math(EXPR length "${end} - ${start}")

    string(SUBSTRING "${phase4_content}"
        ${start} ${length} script)

    set(script_path
        "${CMAKE_CURRENT_BINARY_DIR}/phase4_${kind}_cli.cmake")

    file(WRITE "${script_path}" "${script}")

    add_test(NAME "Phase4.${kind}.CLI"
        COMMAND ${CMAKE_COMMAND}
        "-DENGINE=$<TARGET_FILE:trading_engine>"
        "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/phase4_cli_${kind}"
        "-DDATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/data/replay"
        -P "${script_path}"
    )

    set_tests_properties("Phase4.${kind}.CLI"
        PROPERTIES LABELS "phase4" TIMEOUT 180)

endforeach()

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
