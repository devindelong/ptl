################################################################################
#
# @file CmakeLists.txt
# @brief pico-cpp library cmake build.
# @author Devin DeLong
# @date 2025-01-11 (yyyy-mm-dd)
#
# @copyright Copyright (c) 2025, Devin DeLong
#            See the LICENSE file for details.
#
################################################################################

# Create header only library.
file(GLOB_RECURSE PICO_CPP_SOURCES CONFIGURE_DEPENDS "*.cpp" "*.hpp")
add_library(${PICO_CPP_LIBRARY} STATIC ${PICO_CPP_SOURCES})

 # pull in common dependencies
 target_link_libraries(${PICO_CPP_LIBRARY}
   pico_stdlib  # pico-sdk
   hardware_i2c # pico-sdk
   hardware_spi # pico-sdk
 )

# Set the include directory
target_include_directories(${PICO_CPP_LIBRARY} PUBLIC ${PICO_CPP_INCLUDE_PATH})

# C++ version
target_compile_features(${PICO_CPP_LIBRARY} PUBLIC ${PICO_CPP_CXX_VERSION})
target_compile_options (${PICO_CPP_LIBRARY} PUBLIC -ffunction-sections -fdata-sections -fno-strict-aliasing)
target_link_options (${PICO_CPP_LIBRARY} PUBLIC -Wl,--gc-sections)
