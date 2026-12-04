# SPDX-License-Identifier: MPL-2.0

cmake_minimum_required(VERSION 3.16)

project(CapitalismCoreSimulator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(simulation_core
    src/inventory.cpp
    src/simulation.cpp
    src/simulation_tick.cpp
    src/simulation_persistence.cpp
)

add_library(simulation_runner_lib
    src/runner.cpp
)
target_include_directories(simulation_runner_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(simulation_runner_lib PUBLIC simulation_core)
target_compile_features(simulation_runner_lib PUBLIC cxx_std_17)

target_include_directories(simulation_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(simulation_core PUBLIC cxx_std_17)

if (MSVC)
    target_compile_options(simulation_core PRIVATE /W4 /permissive-)
    target_compile_options(simulation_runner_lib PRIVATE /W4 /permissive-)
else()
    target_compile_options(simulation_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(simulation_runner_lib PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(simulation_runner
    src/main.cpp
)
target_link_libraries(simulation_runner PRIVATE simulation_runner_lib)

option(BUILD_SIMULATION_TESTS "Build simulation unit and scenario tests" ON)

if (BUILD_SIMULATION_TESTS)
    enable_testing()

    add_executable(simulation_tests
        tests/simulation_tests.cpp
    )
    target_link_libraries(simulation_tests PRIVATE simulation_core)

    add_test(NAME simulation_tests COMMAND simulation_tests)

    add_executable(runner_tests tests/runner_tests.cpp)
    target_link_libraries(runner_tests PRIVATE simulation_runner_lib)
    add_test(NAME runner_tests COMMAND runner_tests)
endif()
