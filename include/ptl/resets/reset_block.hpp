/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/system.hpp"

#include <hardware/structs/resets.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace ptl
{

#if PICO_RP2040
/**
 * @brief Hardware blocks that the RESETS block can hold in reset on RP2040.
 *
 * Each value is the block's bit position in the RESET, WDSEL and RESET_DONE registers. Use the
 * ResetBlock alias rather than naming this type directly.
 */
enum class ResetBlock_rp2040 : std::uint32_t
{
   adc = RESET_ADC,               ///< ADC
   busctrl = RESET_BUSCTRL,       ///< Bus fabric control
   dma = RESET_DMA,               ///< DMA
   i2c_0 = RESET_I2C0,            ///< I2C0
   i2c_1 = RESET_I2C1,            ///< I2C1
   io_bank0 = RESET_IO_BANK0,     ///< Bank 0 GPIO function select and interrupts
   io_qspi = RESET_IO_QSPI,       ///< QSPI GPIO function select and interrupts
   jtag = RESET_JTAG,             ///< JTAG
   pads_bank0 = RESET_PADS_BANK0, ///< Bank 0 GPIO pad controls
   pads_qspi = RESET_PADS_QSPI,   ///< QSPI pad controls
   pio_0 = RESET_PIO0,            ///< PIO0
   pio_1 = RESET_PIO1,            ///< PIO1
   pwm = RESET_PWM,               ///< PWM
   rtc = RESET_RTC,               ///< Real-time clock
   spi_0 = RESET_SPI0,            ///< SPI0
   spi_1 = RESET_SPI1,            ///< SPI1
   sys_pll = RESET_PLL_SYS,       ///< System PLL
   syscfg = RESET_SYSCFG,         ///< System configuration
   sysinfo = RESET_SYSINFO,       ///< System information
   tbman = RESET_TBMAN,           ///< Testbench manager
   timer = RESET_TIMER,           ///< Timer
   uart_0 = RESET_UART0,          ///< UART0
   uart_1 = RESET_UART1,          ///< UART1
   usb_pll = RESET_PLL_USB,       ///< USB PLL
   usbctrl = RESET_USBCTRL,       ///< USB controller
};

/**
 * @brief The reset block enum for the target chip.
 */
using ResetBlock = ResetBlock_rp2040;

#endif // PICO_RP2040

#if PICO_RP2350
/**
 * @brief Hardware blocks that the RESETS block can hold in reset on RP2350.
 *
 * Each value is the block's bit position in the RESET, WDSEL and RESET_DONE registers. Use the
 * ResetBlock alias rather than naming this type directly.
 */
enum class ResetBlock_rp2350 : std::uint32_t
{
   adc = RESET_ADC,               ///< ADC
   busctrl = RESET_BUSCTRL,       ///< Bus fabric control
   dma = RESET_DMA,               ///< DMA
   hstx = RESET_HSTX,             ///< HSTX high-speed serial transmit
   i2c_0 = RESET_I2C0,            ///< I2C0
   i2c_1 = RESET_I2C1,            ///< I2C1
   io_bank0 = RESET_IO_BANK0,     ///< Bank 0 GPIO function select and interrupts
   io_qspi = RESET_IO_QSPI,       ///< QSPI GPIO function select and interrupts
   jtag = RESET_JTAG,             ///< JTAG
   pads_bank0 = RESET_PADS_BANK0, ///< Bank 0 GPIO pad controls
   pads_qspi = RESET_PADS_QSPI,   ///< QSPI pad controls
   pio_0 = RESET_PIO0,            ///< PIO0
   pio_1 = RESET_PIO1,            ///< PIO1
   pio_2 = RESET_PIO2,            ///< PIO2
   pwm = RESET_PWM,               ///< PWM
   sha256 = RESET_SHA256,         ///< SHA-256 accelerator
   spi_0 = RESET_SPI0,            ///< SPI0
   spi_1 = RESET_SPI1,            ///< SPI1
   sys_pll = RESET_PLL_SYS,       ///< System PLL
   syscfg = RESET_SYSCFG,         ///< System configuration
   sysinfo = RESET_SYSINFO,       ///< System information
   tbman = RESET_TBMAN,           ///< Testbench manager
   timer_0 = RESET_TIMER0,        ///< Timer 0
   timer_1 = RESET_TIMER1,        ///< Timer 1
   trng = RESET_TRNG,             ///< True random number generator
   uart_0 = RESET_UART0,          ///< UART0
   uart_1 = RESET_UART1,          ///< UART1
   usb_pll = RESET_PLL_USB,       ///< USB PLL
   usbctrl = RESET_USBCTRL,       ///< USB controller
};

/**
 * @brief The reset block enum for the target chip.
 */
using ResetBlock = ResetBlock_rp2350;

#endif // PICO_RP2350

static_assert(system::num_resets == RESET_COUNT);

/**
 * @brief Checks if the reset block is one the target chip has.
 *
 * Every named ResetBlock value passes. This rejects values made with a cast.
 *
 * @tparam Block The reset block.
 */
template <ResetBlock Block>
concept valid_reset_block = std::to_underlying(Block) < std::uint32_t{RESET_COUNT};

/**
 * @brief Checks if every reset block in the list is one the target chip has.
 * @tparam Blocks The reset blocks.
 */
template <ResetBlock... Blocks>
concept all_valid_reset_blocks = (... and valid_reset_block<Blocks>);

/**
 * @brief Gets the RESETS block bit of an SPI instance.
 *
 * Only SPI0 and SPI1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
struct SpiResetBlock;

template <>
struct SpiResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::spi_0>
{
};

template <>
struct SpiResetBlock<1> : std::integral_constant<ResetBlock, ResetBlock::spi_1>
{
};

/**
 * @brief The RESETS block bit of an SPI instance.
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
inline constexpr auto SpiResetBlock_v = SpiResetBlock<Index>::value;

/**
 * @brief Gets the RESETS block bit of an I2C instance.
 *
 * Only I2C0 and I2C1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
struct I2cResetBlock;

template <>
struct I2cResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::i2c_0>
{
};

template <>
struct I2cResetBlock<1> : std::integral_constant<ResetBlock, ResetBlock::i2c_1>
{
};

/**
 * @brief The RESETS block bit of an I2C instance.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
inline constexpr auto I2cResetBlock_v = I2cResetBlock<Index>::value;

/**
 * @brief Gets the RESETS block bit of a PIO instance.
 *
 * PIO0 and PIO1 are specialized on every chip, and PIO2 on RP2350, so any other index fails to
 * compile.
 *
 * @tparam Index The PIO instance number.
 */
template <std::size_t Index>
struct PioResetBlock;

template <>
struct PioResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::pio_0>
{
};

template <>
struct PioResetBlock<1> : std::integral_constant<ResetBlock, ResetBlock::pio_1>
{
};

#if PICO_RP2350
template <>
struct PioResetBlock<2> : std::integral_constant<ResetBlock, ResetBlock::pio_2>
{
};
#endif // PICO_RP2350

/**
 * @brief The RESETS block bit of a PIO instance.
 * @tparam Index The PIO instance number.
 */
template <std::size_t Index>
inline constexpr auto PioResetBlock_v = PioResetBlock<Index>::value;

/**
 * @brief Gets the RESETS block bit of a UART instance.
 *
 * Only UART0 and UART1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The UART instance number.
 */
template <std::size_t Index>
struct UartResetBlock;

template <>
struct UartResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::uart_0>
{
};

template <>
struct UartResetBlock<1> : std::integral_constant<ResetBlock, ResetBlock::uart_1>
{
};

/**
 * @brief The RESETS block bit of a UART instance.
 * @tparam Index The UART instance number.
 */
template <std::size_t Index>
inline constexpr auto UartResetBlock_v = UartResetBlock<Index>::value;

/**
 * @brief Gets the RESETS block bit of a timer instance.
 *
 * RP2040 has a single timer, specialized as index 0. RP2350 has TIMER0 and TIMER1. Any other
 * index fails to compile.
 *
 * @tparam Index The timer instance number.
 */
template <std::size_t Index>
struct TimerResetBlock;

#if PICO_RP2040
template <>
struct TimerResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::timer>
{
};
#endif // PICO_RP2040

#if PICO_RP2350
template <>
struct TimerResetBlock<0> : std::integral_constant<ResetBlock, ResetBlock::timer_0>
{
};

template <>
struct TimerResetBlock<1> : std::integral_constant<ResetBlock, ResetBlock::timer_1>
{
};
#endif // PICO_RP2350

/**
 * @brief The RESETS block bit of a timer instance.
 * @tparam Index The timer instance number.
 */
template <std::size_t Index>
inline constexpr auto TimerResetBlock_v = TimerResetBlock<Index>::value;

} // namespace ptl
