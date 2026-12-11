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
