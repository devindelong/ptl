################################################################################
#
# @file CmakeLists.txt
# @brief Root cmake build.
# @author Devin DeLong
# @date 2025-01-11 (yyyy-mm-dd)
#
# @copyright Copyright (c) 2025, Devin DeLong
#            See the LICENSE file for details.
#
################################################################################

cmake_minimum_required(VERSION 3.27)

# Toolchain config.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Pull in SDK (must be before project)
set (PICO_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/deps/pico-sdk)
include (${PICO_SDK_PATH}/pico_sdk_init.cmake)

# ------------------------------------------------------------------------------
# The Project
# ------------------------------------------------------------------------------

project(pico-cpp VERSION 0.0.1
                 DESCRIPTION "Modern C++ wrapper for pico-sdk"
                 LANGUAGES C CXX ASM)

# Set aliases for the project directories.
set(PICO_CPP_ROOT_PATH           ${PROJECT_SOURCE_DIR})
set(PICO_CPP_INCLUDE_PATH        ${PROJECT_SOURCE_DIR}/include)
set(PICO_CPP_CMAKE_PATH          ${PROJECT_SOURCE_DIR}/cmake)
set(PICO_CPP_CMAKE_MODULE_PATH   ${PROJECT_SOURCE_DIR}/cmake)
set(PICO_CPP_SOURCE_PATH         ${PROJECT_SOURCE_DIR}/src)
set(PICO_CPP_EXAMPLES_PATH       ${PROJECT_SOURCE_DIR}/examples)
set(PICO_CPP_TEST_PATH           ${PROJECT_SOURCE_DIR}/test)
set(PICO_CPP_SCRIPTS_PATH        ${PROJECT_SOURCE_DIR}/scripts)


# Append to CMake's module search paths.
list(APPEND CMAKE_MODULE_PATH ${PICO_CPP_CMAKE_MODULE_PATH})

# Initialize the SDK
pico_sdk_init()

# Create a variable for C++ version to use globally.
set(PICO_CPP_CXX_VERSION cxx_std_23)

# pico-cpp library
set(PICO_CPP_LIBRARY ${CMAKE_PROJECT_NAME})

# ------------------------------------------------------------------------------
# Traverse subdirectories
# ------------------------------------------------------------------------------

add_subdirectory (${PICO_SDK_PATH})
add_subdirectory (${PICO_CPP_SOURCE_PATH})
add_subdirectory (${PICO_CPP_EXAMPLES_PATH})
