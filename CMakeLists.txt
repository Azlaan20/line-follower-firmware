cmake_minimum_required(VERSION 3.20)
project(line_follower_firmware CXX)

option(BASELINE "Build the sketches from 2023 into the simulator (tools/fetch_baseline.py first)" OFF)
option(SANITIZE "Address and undefined behaviour checks" OFF)
option(COVERAGE "Coverage of the control core" OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_EXTENSIONS OFF)
# Same results on every computer: no fused multiply-add
add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -ffp-contract=off)
if(SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()
if(WIN32)
  add_link_options(-static)
endif()

file(GLOB CORE lib/linecore/src/*.cpp)
add_library(linecore STATIC ${CORE})
target_include_directories(linecore PUBLIC lib/linecore/src)
target_compile_options(linecore PRIVATE -Wconversion -Werror)
set_target_properties(linecore PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
if(COVERAGE)
  target_compile_options(linecore PRIVATE -O0 --coverage)
  target_link_options(linecore PUBLIC --coverage)
endif()

add_library(sim STATIC sim/track.cpp sim/world.cpp)
target_include_directories(sim PUBLIC sim)
target_link_libraries(sim PUBLIC linecore)
target_compile_features(sim PUBLIC cxx_std_14)

add_executable(lfsim sim/main.cpp)
target_link_libraries(lfsim PRIVATE sim)
if(BASELINE)
  target_sources(lfsim PRIVATE baseline/run.cpp)
  target_include_directories(lfsim PRIVATE baseline build/baseline)
  target_compile_definitions(lfsim PRIVATE WITH_BASELINE)
  set_source_files_properties(baseline/run.cpp PROPERTIES COMPILE_OPTIONS "-Wno-parentheses")
endif()

add_executable(lfio emulation/io.cpp)
target_link_libraries(lfio PRIVATE sim)

enable_testing()
include(FetchContent)
FetchContent_Declare(doctest
  URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.12.tar.gz
  URL_HASH SHA256=73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70
  SOURCE_SUBDIR none)
FetchContent_MakeAvailable(doctest)
add_executable(tests tests/test_sensors.cpp tests/test_motors.cpp tests/test_robot.cpp tests/test_simulation.cpp)
target_include_directories(tests SYSTEM PRIVATE ${doctest_SOURCE_DIR}/doctest)
target_link_libraries(tests PRIVATE sim)
add_test(NAME tests COMMAND tests)
