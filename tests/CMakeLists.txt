# Host-side unit tests for the I2C slave library and both examples, against
# the fake Pico SDK in fakes/ (a simulated bus between i2c0 and i2c1). Not
# part of the firmware build, which needs the real SDK:
#   cmake -S tests -B build && cmake --build build && ctest --test-dir build
# -DCOVERAGE=ON adds gcc --coverage, for gcovr.
cmake_minimum_required(VERSION 3.16)
project(pico_i2c_slave_tests C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COVERAGE "Build with gcc --coverage" OFF)
if(COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()
add_compile_options(-Wall -Wextra)
# Function-like macros the Pico SDK's headers define (gcc and clang take
# them on the command line; add_compile_definitions would drop them).
add_compile_options("-D__not_in_flash_func(func_name)=func_name" "-DMIN(a,b)=((b)<(a)?(b):(a))")

set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/..)

# The library under test, built against the fakes.
add_library(i2c_slave_host STATIC ${REPO}/i2c_slave/i2c_slave.c fakes/fake_pico.c)
target_include_directories(i2c_slave_host PUBLIC fakes ${REPO}/i2c_slave/include ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(test_i2c_slave test_i2c_slave.cpp)
target_link_libraries(test_i2c_slave PRIVATE i2c_slave_host)

# Each example's main() is renamed so that a test can run it.
add_executable(test_example_mem test_example_mem.cpp ${REPO}/example_mem/example_mem.c)
set_source_files_properties(${REPO}/example_mem/example_mem.c PROPERTIES COMPILE_DEFINITIONS main=example_mem_main)
target_link_libraries(test_example_mem PRIVATE i2c_slave_host)

add_library(wire_host STATIC ${REPO}/example_mem_wire/Wire.cpp)
target_include_directories(wire_host PUBLIC ${REPO}/example_mem_wire)
target_link_libraries(wire_host PUBLIC i2c_slave_host)

add_executable(test_example_mem_wire test_example_mem_wire.cpp ${REPO}/example_mem_wire/example_mem_wire.cpp)
set_source_files_properties(${REPO}/example_mem_wire/example_mem_wire.cpp
    PROPERTIES COMPILE_DEFINITIONS main=example_mem_wire_main)
target_link_libraries(test_example_mem_wire PRIVATE wire_host)

add_executable(test_wire test_wire.cpp)
target_link_libraries(test_wire PRIVATE wire_host)

enable_testing()
add_test(NAME i2c_slave COMMAND test_i2c_slave)
add_test(NAME example_mem_round_trip COMMAND test_example_mem round-trip)
add_test(NAME example_mem_no_slave COMMAND test_example_mem no-slave)
add_test(NAME example_mem_short_write COMMAND test_example_mem short-write)
add_test(NAME example_mem_wire_round_trip COMMAND test_example_mem_wire round-trip)
add_test(NAME example_mem_wire_no_slave COMMAND test_example_mem_wire no-slave)
add_test(NAME example_mem_wire_short_write COMMAND test_example_mem_wire short-write)
add_test(NAME wire COMMAND test_wire)
