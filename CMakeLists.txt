# ==============================================================================
#
# Copyright (c) 2026 Devin DeLong
# SPDX-License-Identifier: BSD-3-clause
#
# Licensed under the BSD 3-Clause License.
# See the license file in the project root for full license information.
#
# ==============================================================================

cmake_minimum_required(VERSION 3.27)

# Pull in SDK (must be before project)
set (PICO_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/deps/pico-sdk)
include (${PICO_SDK_PATH}/pico_sdk_init.cmake)

# ------------------------------------------------------------------------------
# The Project
# ------------------------------------------------------------------------------

project(ptl VERSION 0.0.1
            DESCRIPTION "Modern C++ wrapper for pico-sdk"
            LANGUAGES C CXX ASM)

option(ENABLE_EXAMPLES "Enable example apps" ${PROJECT_IS_TOP_LEVEL})

# Set aliases for the project directories.
set(PTL_ROOT_PATH           ${PROJECT_SOURCE_DIR})
set(PTL_INCLUDE_PATH        ${PROJECT_SOURCE_DIR}/include)
set(PTL_CMAKE_PATH          ${PROJECT_SOURCE_DIR}/cmake)
set(PTL_CMAKE_MODULE_PATH   ${PROJECT_SOURCE_DIR}/cmake)
set(PTL_SOURCE_PATH         ${PROJECT_SOURCE_DIR}/src)
set(PTL_EXAMPLES_PATH       ${PROJECT_SOURCE_DIR}/examples)
set(PTL_TEST_PATH           ${PROJECT_SOURCE_DIR}/test)
set(PTL_SCRIPTS_PATH        ${PROJECT_SOURCE_DIR}/scripts)
set(PTL_PIO_PATH            ${PROJECT_SOURCE_DIR}/pio)


# Append to CMake's module search paths.
list(APPEND CMAKE_MODULE_PATH ${PTL_CMAKE_MODULE_PATH})

# Initialize the SDK
pico_sdk_init()

# Create a variable for C++ version to use globally.
set(PTL_CXX_VERSION cxx_std_26)

# ptl library
set(PTL_LIBRARY ${CMAKE_PROJECT_NAME})

# ------------------------------------------------------------------------------
# Generate .clangd
# ------------------------------------------------------------------------------

add_custom_command(
  OUTPUT ${PTL_ROOT_PATH}/.clangd
  COMMAND ${PTL_SCRIPTS_PATH}/generate_clangd.sh ${CMAKE_CXX_COMPILER}
  WORKING_DIRECTORY ${PTL_ROOT_PATH}
  COMMENT "Generating .clangd from compiler include paths"
  VERBATIM
)

add_custom_target(
  generate_clangd ALL
  DEPENDS ${PTL_ROOT_PATH}/.clangd
)

set_property(DIRECTORY APPEND PROPERTY ADDITIONAL_MAKE_CLEAN_FILES ${PTL_ROOT_PATH}/.clangd)

# ------------------------------------------------------------------------------
# Traverse subdirectories
# ------------------------------------------------------------------------------

add_subdirectory (${PICO_SDK_PATH})
add_subdirectory (${PTL_SOURCE_PATH})
add_subdirectory (${PTL_PIO_PATH})

message (STATUS "Building example apps - ${ENABLE_EXAMPLES}")
if (ENABLE_EXAMPLES)
  add_subdirectory (${PTL_EXAMPLES_PATH})
endif()
