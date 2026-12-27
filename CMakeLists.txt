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
add_executable(riptide_tests tests/engine/order_book_tests.cpp tests/engine/fuzz_tests.cpp src/order_book.cpp
        tests/engine/events_test.cpp
        tests/simulation/simulation_tests.cpp
        src/noise_trader.cpp
        src/Simulator.cpp
        src/tracker.cpp
)
target_link_libraries(riptide_tests PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(riptide_tests)
