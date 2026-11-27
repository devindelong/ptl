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

# The pico-sdk libraries ptl uses directly. PUBLIC because ptl's headers include their headers.
target_link_libraries(${PTL_LIBRARY} PUBLIC
   hardware_clocks  # clock_get_hz()
   hardware_irq     # gpio_irq.cpp: shared IRQ handler
   hardware_pio     # devices/pio/ws2812.hpp
   hardware_structs # register structs for every driver
   hardware_sync    # gpio_irq.hpp
   pico_time        # chrono.hpp, ws2812.hpp
)

# Set the include directory
target_include_directories(${PTL_LIBRARY} PUBLIC ${PTL_INCLUDE_PATH})

# C++ version
target_compile_features(${PTL_LIBRARY} PUBLIC ${PTL_CXX_VERSION})
target_compile_options (${PTL_LIBRARY} PUBLIC -ffunction-sections -fdata-sections -fno-strict-aliasing)
target_link_options (${PTL_LIBRARY} PUBLIC -Wl,--gc-sections)
