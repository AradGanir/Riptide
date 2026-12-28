cmake_minimum_required(VERSION 4.2)
project(Riptide)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Catch memory bugs and undefined behaviour in Debug builds only (slows the program down)
add_compile_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)

add_executable(Riptide src/main.cpp
        src/types.h
        src/order_book.cpp
        src/order_book.h
        src/events.h
        src/event_buffer.cpp
        src/event_buffer.h
        src/noise_trader.h
        src/noise_trader.cpp
        src/Simulator.cpp
        src/Simulator.h
        src/tracker.cpp
        src/tracker.h
        src/market_maker.cpp
        src/market_maker.h
        src/utils.h
        src/messages.h
)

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

# The new order book in engine/
add_executable(riptide_tests
        tests/engine/book_view.h
        tests/engine/order_book_tests.cpp
        tests/engine/fuzz_tests.cpp
        engine/include/riptide/types.h
        engine/include/riptide/level.h
        engine/include/riptide/orderbook.h
        engine/src/level.cpp
        engine/src/orderbook.cpp
        engine/include/riptide/events.h
)
target_include_directories(riptide_tests PRIVATE engine/include) # allows #include "riptide/..."
target_link_libraries(riptide_tests PRIVATE GTest::gtest_main)
gtest_discover_tests(riptide_tests)

# Events and simulation still use the old book in src/. Both books are called OrderBook,
# so they can't be in the same program.
add_executable(riptide_old_book_tests
        tests/engine/events_test.cpp
        tests/simulation/simulation_tests.cpp
        src/order_book.cpp
        src/noise_trader.cpp
        src/Simulator.cpp
        src/tracker.cpp
)
target_link_libraries(riptide_old_book_tests PRIVATE GTest::gtest_main)
gtest_discover_tests(riptide_old_book_tests)
