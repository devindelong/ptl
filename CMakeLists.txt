################################################################################
#
# @file CmakeLists.txt
# @brief Root cmake build.
# @author Devin DeLong
# @date 2025-01-11
#
# @copyright Copyright (c) 2025, Devin DeLong
#            See the LICENSE file for details.
#
################################################################################

cmake_minimum_required(VERSION 3.27)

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
set(PICO_CPP_PIO_PATH            ${PROJECT_SOURCE_DIR}/pio)


# Append to CMake's module search paths.
list(APPEND CMAKE_MODULE_PATH ${PICO_CPP_CMAKE_MODULE_PATH})

# Initialize the SDK
pico_sdk_init()

# Create a variable for C++ version to use globally.
set(PICO_CPP_CXX_VERSION cxx_std_26)

# pico-cpp library
set(PICO_CPP_LIBRARY ${CMAKE_PROJECT_NAME})

# ------------------------------------------------------------------------------
# Generate .clangd
# ------------------------------------------------------------------------------

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_custom_command(
  OUTPUT ${PICO_CPP_ROOT_PATH}/.clangd
  COMMAND ${PICO_CPP_SCRIPTS_PATH}/generate_clangd.sh ${CMAKE_CXX_COMPILER}
  WORKING_DIRECTORY ${PICO_CPP_ROOT_PATH}
  COMMENT "Generating .clangd from compiler include paths"
  VERBATIM
)

add_custom_target(
  generate_clangd ALL
  DEPENDS ${PICO_CPP_ROOT_PATH}/.clangd
)

set_property(DIRECTORY APPEND PROPERTY ADDITIONAL_MAKE_CLEAN_FILES ${PICO_CPP_ROOT_PATH}/.clangd)

# ------------------------------------------------------------------------------
# Traverse subdirectories
# ------------------------------------------------------------------------------

add_subdirectory (${PICO_SDK_PATH})
add_subdirectory (${PICO_CPP_SOURCE_PATH})
add_subdirectory (${PICO_CPP_PIO_PATH})
add_subdirectory (${PICO_CPP_EXAMPLES_PATH})
