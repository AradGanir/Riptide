cmake_minimum_required(VERSION 4.2)
project(Riptide)

set(CMAKE_CXX_STANDARD 20)

add_executable(Riptide main.cpp
        LOB.cpp
        LOB.h
        types.h
        order_book.cpp
        order_book.h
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
add_executable(riptide_tests tests/order_book_tests.cpp order_book.cpp)
target_link_libraries(riptide_tests PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(riptide_tests)
