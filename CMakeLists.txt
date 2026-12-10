# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(kpb
    VERSION 0.1.0
    DESCRIPTION "Kobalt Package Builder"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The project does not use C++20 modules; scanning only adds GCC-specific flags.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(KPB_BUILD_TESTS "Build the unit tests" ON)
option(KPB_WERROR "Treat compiler warnings as errors (used in CI)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(KpbWarnings)

add_subdirectory(src/libkpb)
add_subdirectory(src/kpb)
add_subdirectory(po)

if(KPB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
