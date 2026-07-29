cmake_minimum_required(VERSION 3.16)
project(lob_matching_engine CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

include_directories(include)

add_library(lob_core
    src/matching_engine.cpp
)

add_executable(demo src/main.cpp)
target_link_libraries(demo lob_core)

add_executable(benchmark bench/benchmark.cpp)
target_link_libraries(benchmark lob_core)

add_executable(tests tests/test_order_book.cpp)
target_link_libraries(tests lob_core)

enable_testing()
add_test(NAME unit_tests COMMAND tests)
