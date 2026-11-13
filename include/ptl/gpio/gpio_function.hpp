/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/gpio/constants.hpp"

#include <hardware/structs/io_bank0.h>

#include <cstdint>

namespace ptl
{

#if PICO_RP2040
/**
 * @brief Peripheral functions that can be selected for a bank 0 GPIO on RP2040.
 *
 * Each function is only available on certain pins; see the GPIO function table in the
 * RP2040 datasheet. Use the GpioFunction alias rather than naming this type directly.
 */
enum class GpioFunction_rp2040 : std::uint32_t
{
   xip = GPIO_FUNC_XIP,   ///< XIP (function 0)
   spi = GPIO_FUNC_SPI,   ///< SPI0 or SPI1, depending on the pin
   uart = GPIO_FUNC_UART, ///< UART0 or UART1, depending on the pin
   i2c = GPIO_FUNC_I2C,   ///< I2C0 or I2C1, depending on the pin
   pwm = GPIO_FUNC_PWM,   ///< PWM slice output, or input on channel B pins
   sio = GPIO_FUNC_SIO,   ///< Software control through SIO (BasicGpio, GpioGroup)
   pio0 = GPIO_FUNC_PIO0, ///< PIO0
   pio1 = GPIO_FUNC_PIO1, ///< PIO1
   gpck = GPIO_FUNC_GPCK, ///< Clock input or output (GPIN / GPOUT)
   usb = GPIO_FUNC_USB,   ///< USB VBUS detect, overcurrent detect or VBUS enable
   none = GPIO_FUNC_NULL  ///< No function; the pin is not connected to any peripheral
};

/**
 * @brief The GPIO function enum for the target chip.
 */
using GpioFunction = GpioFunction_rp2040;

#endif // PICO_RP2040

#if PICO_RP2350
/**
 * @brief Peripheral functions that can be selected for a bank 0 GPIO on RP2350.
 *
 * Each function is only available on certain pins; see the GPIO function table in the
 * RP2350 datasheet. Use the GpioFunction alias rather than naming this type directly.
 */
enum class GpioFunction_rp2350 : std::uint32_t
{
   hstx = GPIO_FUNC_HSTX,       ///< HSTX high-speed serial transmit (GPIOs 12 to 19)
   spi = GPIO_FUNC_SPI,         ///< SPI0 or SPI1, depending on the pin
   uart = GPIO_FUNC_UART,       ///< UART0 or UART1, depending on the pin
   i2c = GPIO_FUNC_I2C,         ///< I2C0 or I2C1, depending on the pin
   pwm = GPIO_FUNC_PWM,         ///< PWM slice output, or input on channel B pins
   sio = GPIO_FUNC_SIO,         ///< Software control through SIO (BasicGpio, GpioGroup)
   pio0 = GPIO_FUNC_PIO0,       ///< PIO0
   pio1 = GPIO_FUNC_PIO1,       ///< PIO1
   pio2 = GPIO_FUNC_PIO2,       ///< PIO2
   gpck = GPIO_FUNC_GPCK,       ///< Clock input or output (GPIN / GPOUT)
   xip_cs1 = GPIO_FUNC_XIP_CS1, ///< Chip select for a second QSPI memory device
   coresight_trace = GPIO_FUNC_CORESIGHT_TRACE, ///< CoreSight trace port
   usb = GPIO_FUNC_USB,           ///< USB VBUS detect, overcurrent detect or VBUS enable
   uart_aux = GPIO_FUNC_UART_AUX, ///< UART TX/RX on the pins otherwise used for CTS/RTS
   none = GPIO_FUNC_NULL          ///< No function; the pin is not connected to any peripheral
};

/**
 * @brief The GPIO function enum for the target chip.
 */
using GpioFunction = GpioFunction_rp2350;

#endif // PICO_RP2350

} // namespace ptl
