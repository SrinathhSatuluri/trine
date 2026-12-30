cmake_minimum_required(VERSION 3.20)
project(trine LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# One place for binaries on every platform. The empty expression keeps Visual Studio
# from adding a Release or Debug folder.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin$<0:>)

option(TRINE_SANITIZE "Build with address and undefined behavior sanitizers" OFF)

add_library(trine_options INTERFACE)
target_compile_features(trine_options INTERFACE cxx_std_20)
if(MSVC)
    target_compile_options(trine_options INTERFACE /W4 /permissive-)
else()
    target_compile_options(trine_options INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    if(TRINE_SANITIZE)
        target_compile_options(trine_options INTERFACE -fsanitize=address,undefined -fno-sanitize-recover=all)
        target_link_options(trine_options INTERFACE -fsanitize=address,undefined)
    endif()
endif()

add_library(trine_core src/log.cpp src/network.cpp src/cluster.cpp src/simulation.cpp)
target_include_directories(trine_core PUBLIC include)
target_link_libraries(trine_core PUBLIC trine_options)

add_executable(trine apps/trine.cpp)
target_link_libraries(trine PRIVATE trine_core)

find_package(Threads REQUIRED)
add_executable(export_viewer apps/export_viewer.cpp)
target_link_libraries(export_viewer PRIVATE trine_core Threads::Threads)

enable_testing()
foreach(name IN ITEMS log network cluster simulation)
    add_executable(${name}_test tests/${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE trine_core)
    add_test(NAME ${name} COMMAND ${name}_test)
endforeach()
