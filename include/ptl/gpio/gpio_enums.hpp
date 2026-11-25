/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/regs/io_bank0.h>
#include <hardware/structs/io_bank0.h>
#include <hardware/structs/pads_bank0.h>

#include <cstdint>
#include <utility>

namespace ptl
{

// ----------------------------------------------------------------------------------------------
// Function
// ----------------------------------------------------------------------------------------------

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

// ----------------------------------------------------------------------------------------------
// Direction and output level
// ----------------------------------------------------------------------------------------------

/**
 * @brief Direction of a GPIO under SIO control.
 */
enum class GpioDirection : bool
{
   input = false, ///< Output driver off; the pin can be read
   output = true  ///< Output driver on; the pin drives the output level
};

/**
 * @brief Output level of a GPIO under SIO control.
 */
enum class GpioOutput : bool
{
   low = 0, ///< Drive low
   high = 1 ///< Drive high
};

// ----------------------------------------------------------------------------------------------
// Pad
// ----------------------------------------------------------------------------------------------

/**
 * @brief Output slew rate of a GPIO pad.
 *
 * Slow edges reduce ringing, EMI and ground bounce. Fast edges are needed for high-frequency
 * signals. Both chips reset to @c slow.
 */
enum class GpioSlewRate : std::uint32_t
{
   slow = 0, ///< Slew rate limiting enabled
   fast = 1  ///< Slew rate limiting disabled
};

/**
 * @brief Output drive strength of a GPIO pad.
 *
 * The nominal current the output can source or sink while holding a valid logic level. Higher
 * settings give faster edges into a capacitive load, at the cost of more current and noise.
 * Both chips reset to @c milliamps_4.
 */
enum class GpioDriveStrength : std::uint32_t
{
   milliamps_2 = PADS_BANK0_GPIO0_DRIVE_VALUE_2MA,   ///< 2 mA
   milliamps_4 = PADS_BANK0_GPIO0_DRIVE_VALUE_4MA,   ///< 4 mA
   milliamps_8 = PADS_BANK0_GPIO0_DRIVE_VALUE_8MA,   ///< 8 mA
   milliamps_12 = PADS_BANK0_GPIO0_DRIVE_VALUE_12MA, ///< 12 mA
};

/**
 * @brief Internal pull resistor configuration of a GPIO pad.
 *
 * The values are the pad register's PUE and PDE bits. They are independent, and enabling both
 * gives a bus keeper. Both chips reset to @c down.
 */
enum class GpioPull : std::uint32_t
{
   none = 0,                         ///< No pull; an undriven pin floats
   down = PADS_BANK0_GPIO0_PDE_BITS, ///< Pull-down to ground
   up = PADS_BANK0_GPIO0_PUE_BITS,   ///< Pull-up to IOVDD
   bus_keep = PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS, ///< Weakly hold the last level
};

// ----------------------------------------------------------------------------------------------
// Interrupt
// ----------------------------------------------------------------------------------------------

/**
 * @brief GPIO interrupt events. Combine them with @c |.
 *
 * Edge events are latched in hardware until they are acknowledged. The interrupt dispatcher
 * acknowledges them before calling the callback. Level events cannot be acknowledged: they stay
 * active, and keep the interrupt firing, for as long as the pin holds the level. A callback for
 * a level event must disable that event or remove the level before returning.
 */
enum class GpioIrqEvent : std::uint32_t
{
   none = 0,                                             ///< No events
   level_low = IO_BANK0_INTR0_GPIO0_LEVEL_LOW_BITS,      ///< Pin is low
   level_high = IO_BANK0_INTR0_GPIO0_LEVEL_HIGH_BITS,    ///< Pin is high
   edge_fall = IO_BANK0_INTR0_GPIO0_EDGE_LOW_BITS,       ///< Pin went from high to low
   edge_rise = IO_BANK0_INTR0_GPIO0_EDGE_HIGH_BITS,      ///< Pin went from low to high
   edge_any = edge_fall | edge_rise,                     ///< Either edge
   all = level_low | level_high | edge_fall | edge_rise, ///< Every event
};

[[nodiscard]] constexpr auto operator|(GpioIrqEvent lhs, GpioIrqEvent rhs) noexcept
   -> GpioIrqEvent
{
   return static_cast<GpioIrqEvent>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator&(GpioIrqEvent lhs, GpioIrqEvent rhs) noexcept
   -> GpioIrqEvent
{
   return static_cast<GpioIrqEvent>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator^(GpioIrqEvent lhs, GpioIrqEvent rhs) noexcept
   -> GpioIrqEvent
{
   return static_cast<GpioIrqEvent>(std::to_underlying(lhs) ^ std::to_underlying(rhs));
}

/// Complement within the four event bits.
[[nodiscard]] constexpr auto operator~(GpioIrqEvent value) noexcept -> GpioIrqEvent
{
   return value ^ GpioIrqEvent::all;
}

constexpr auto operator|=(GpioIrqEvent& lhs, GpioIrqEvent rhs) noexcept -> GpioIrqEvent&
{
   return lhs = lhs | rhs;
}

constexpr auto operator&=(GpioIrqEvent& lhs, GpioIrqEvent rhs) noexcept -> GpioIrqEvent&
{
   return lhs = lhs & rhs;
}

constexpr auto operator^=(GpioIrqEvent& lhs, GpioIrqEvent rhs) noexcept -> GpioIrqEvent&
{
   return lhs = lhs ^ rhs;
}

/**
 * @brief Checks whether @p events contains any of the events in @p mask.
 * @param events The events to check.
 * @param mask The events to look for.
 * @return True if at least one event in @p mask is set in @p events.
 */
[[nodiscard]] constexpr auto has_any(GpioIrqEvent events, GpioIrqEvent mask) noexcept -> bool
{
   return (events & mask) != GpioIrqEvent::none;
}

} // namespace ptl
