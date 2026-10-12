/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/gpio/constants.hpp"

#include <hardware/structs/io_bank0.h>

namespace picocpp
{

#if PICO_RP2040
enum class gpio_function_rp2040 : GpioRegister
{
   xip = GPIO_FUNC_XIP,
   spi = GPIO_FUNC_SPI,
   uart = GPIO_FUNC_UART,
   i2c = GPIO_FUNC_I2C,
   pwm = GPIO_FUNC_PWM,
   sio = GPIO_FUNC_SIO,
   pio0 = GPIO_FUNC_PIO0,
   pio1 = GPIO_FUNC_PIO1,
   gpck = GPIO_FUNC_GPCK,
   usb = GPIO_FUNC_USB,
   none = GPIO_FUNC_NULL
};

using gpio_function = gpio_function_rp2040;

#endif // PICO_RP2040

#if PICO_RP2350
enum class gpio_function_rp2350 : GpioRegister
{
   hstx = GPIO_FUNC_HSTX,
   spi = GPIO_FUNC_SPI,
   uart = GPIO_FUNC_UART,
   i2c = GPIO_FUNC_I2C,
   pwm = GPIO_FUNC_PWM,
   sio = GPIO_FUNC_SIO,
   pio0 = GPIO_FUNC_PIO0,
   pio1 = GPIO_FUNC_PIO1,
   pio2 = GPIO_FUNC_PIO2,
   gpck = GPIO_FUNC_GPCK,
   xip_cs1 = GPIO_FUNC_XIP_CS1,
   coresight_trace = GPIO_FUNC_CORESIGHT_TRACE,
   usb = GPIO_FUNC_USB,
   uart_aux = GPIO_FUNC_UART_AUX,
   none = GPIO_FUNC_NULL
};

using gpio_function = gpio_function_rp2350;

#endif // PICO_RP2350

} // namespace picocpp
