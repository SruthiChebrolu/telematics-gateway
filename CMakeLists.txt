cmake_minimum_required(VERSION 3.20)
project(telematics_gateway LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

option(ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan" OFF)
if(ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(tgcore src/frame.cpp src/tracker.cpp)
target_include_directories(tgcore PUBLIC include)

add_executable(telematics-gateway src/main.cpp)
target_link_libraries(telematics-gateway PRIVATE tgcore)

add_executable(telematics-sim tools/simulator.cpp)
target_link_libraries(telematics-sim PRIVATE tgcore)

enable_testing()
add_executable(unit_tests tests/test_main.cpp)
target_link_libraries(unit_tests PRIVATE tgcore)
add_test(NAME unit_tests COMMAND unit_tests)
