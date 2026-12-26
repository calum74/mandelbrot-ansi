# cutty needs 3.28
cmake_minimum_required(VERSION 3.28)

project(mandelbrot-ansi VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# This is far too slow when it isn't optimized
get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

enable_testing()
add_subdirectory(mandelbrot)
add_subdirectory(cutty)
add_subdirectory(src)
add_subdirectory(test)
