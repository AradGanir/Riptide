cmake_minimum_required(VERSION 4.2)
project(Riptide)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Catch memory bugs and undefined behaviour in Debug builds only (slows the program down)
add_compile_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)

add_library(riptide_engine
        engine/src/level.cpp
        engine/src/orderbook.cpp
        engine/src/exchange.cpp
        engine/src/trader.cpp
        engine/include/riptide/trader.h
        simulation/traders/noisetrader.cpp
        simulation/traders/noisetrader.h
)
target_include_directories(riptide_engine PUBLIC engine/include) # allows #include "riptide/..."

add_library(riptide_simulation
        simulation/Simulator.cpp
        simulation/tracker.cpp
        simulation/noise_trader.cpp
        simulation/market_maker.cpp
        simulation/traders/noisetrader.cpp
        simulation/traders/noisetrader.h
)
target_include_directories(riptide_simulation PUBLIC simulation)
target_link_libraries(riptide_simulation PUBLIC riptide_engine)

add_executable(simulate apps/simulate.cpp
        simulation/traders/noisetrader.cpp
        simulation/traders/noisetrader.h)
target_link_libraries(simulate PRIVATE riptide_simulation)

# --- Tests (GoogleTest) ---
include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

add_executable(riptide_tests
        tests/engine/order_book_tests.cpp
        tests/engine/events_test.cpp
        tests/engine/fuzz_tests.cpp
        tests/simulation/simulation_tests.cpp
)
target_link_libraries(riptide_tests PRIVATE riptide_simulation GTest::gtest_main)
gtest_discover_tests(riptide_tests)
