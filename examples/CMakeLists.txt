################################################################################
#
# @file CmakeLists.txt
# @brief pico-cpp/examples cmake build.
# @author Devin DeLong
# @date 2025-01-11 (yyyy-mm-dd)
#
# @copyright Copyright (c) 2025, Devin DeLong
#            See the LICENSE file for details.
#
################################################################################

file(GLOB_RECURSE PICO_EXAMPLE_SOURCES CONFIGURE_DEPENDS "*.cpp")

# Maybe we can do a lop here
foreach(SOURCE ${PICO_EXAMPLE_SOURCES})

  get_filename_component(SOURCE_NAME ${SOURCE} NAME_WE)

  add_executable(${SOURCE_NAME} ${SOURCE})

  # pull in common dependencies
  target_link_libraries(${SOURCE_NAME}
    pico_stdlib
    hardware_i2c
    hardware_pio
    pico_cyw43_arch_none
    ${PICO_CPP_LIBRARY})
  target_compile_features(${SOURCE_NAME} PRIVATE ${PICO_ONE_CXX_VERSION})

  # create map/bin/hex file etc.
  pico_add_extra_outputs(${SOURCE_NAME})

  # enable usb output, disable uart output
  pico_enable_stdio_usb(${SOURCE_NAME} 1)
  pico_enable_stdio_uart(${SOURCE_NAME} 0)

endforeach()
