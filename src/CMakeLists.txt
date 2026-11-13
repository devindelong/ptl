################################################################################
#
# @file CmakeLists.txt
# @brief ptl library cmake build.
# @author Devin DeLong
# @date 2025-01-11 (yyyy-mm-dd)
#
# @copyright Copyright (c) 2025, Devin DeLong
#            See the LICENSE file for details.
#
################################################################################

# Create header only library.
file(GLOB_RECURSE PTL_SOURCES CONFIGURE_DEPENDS "*.cpp" "*.hpp")
add_library(${PTL_LIBRARY} STATIC ${PTL_SOURCES})

 # pull in common dependencies
 target_link_libraries(${PTL_LIBRARY}
   pico_stdlib  # pico-sdk
   hardware_i2c # pico-sdk
   hardware_spi # pico-sdk
   hardware_pio # pico-sdk
 )

# Set the include directory
target_include_directories(${PTL_LIBRARY} PUBLIC ${PTL_INCLUDE_PATH})

# C++ version
target_compile_features(${PTL_LIBRARY} PUBLIC ${PTL_CXX_VERSION})
target_compile_options (${PTL_LIBRARY} PUBLIC -ffunction-sections -fdata-sections -fno-strict-aliasing)
target_link_options (${PTL_LIBRARY} PUBLIC -Wl,--gc-sections)
