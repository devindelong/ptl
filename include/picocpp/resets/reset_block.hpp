/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "picocpp/system.hpp"

#include <hardware/structs/resets.h>

#include <cstdint>
#include <utility>

namespace picocpp
{

/**
 * @brief The type of the RESETS block's 32-bit registers.
 */
using ResetRegister = std::uint32_t;

#if PICO_RP2040
/**
 * @brief Hardware blocks that the RESETS block can hold in reset on RP2040.
 *
 * Each value is the block's bit position in the RESET, WDSEL and RESET_DONE registers. Use the
 * ResetBlock alias rather than naming this type directly.
 */
enum class ResetBlock_rp2040 : ResetRegister
{
   adc = RESET_ADC,               ///< ADC
   busctrl = RESET_BUSCTRL,       ///< Bus fabric control
   dma = RESET_DMA,               ///< DMA
   i2c0 = RESET_I2C0,             ///< I2C0
   i2c1 = RESET_I2C1,             ///< I2C1
   io_bank0 = RESET_IO_BANK0,     ///< Bank 0 GPIO function select and interrupts
   io_qspi = RESET_IO_QSPI,       ///< QSPI GPIO function select and interrupts
   jtag = RESET_JTAG,             ///< JTAG
   pads_bank0 = RESET_PADS_BANK0, ///< Bank 0 GPIO pad controls
   pads_qspi = RESET_PADS_QSPI,   ///< QSPI pad controls
   pio0 = RESET_PIO0,             ///< PIO0
   pio1 = RESET_PIO1,             ///< PIO1
   pll_sys = RESET_PLL_SYS,       ///< System PLL
   pll_usb = RESET_PLL_USB,       ///< USB PLL
   pwm = RESET_PWM,               ///< PWM
   rtc = RESET_RTC,               ///< Real-time clock
   spi0 = RESET_SPI0,             ///< SPI0
   spi1 = RESET_SPI1,             ///< SPI1
   syscfg = RESET_SYSCFG,         ///< System configuration
   sysinfo = RESET_SYSINFO,       ///< System information
   tbman = RESET_TBMAN,           ///< Testbench manager
   timer = RESET_TIMER,           ///< Timer
   uart0 = RESET_UART0,           ///< UART0
   uart1 = RESET_UART1,           ///< UART1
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
enum class ResetBlock_rp2350 : ResetRegister
{
   adc = RESET_ADC,               ///< ADC
   busctrl = RESET_BUSCTRL,       ///< Bus fabric control
   dma = RESET_DMA,               ///< DMA
   hstx = RESET_HSTX,             ///< HSTX high-speed serial transmit
   i2c0 = RESET_I2C0,             ///< I2C0
   i2c1 = RESET_I2C1,             ///< I2C1
   io_bank0 = RESET_IO_BANK0,     ///< Bank 0 GPIO function select and interrupts
   io_qspi = RESET_IO_QSPI,       ///< QSPI GPIO function select and interrupts
   jtag = RESET_JTAG,             ///< JTAG
   pads_bank0 = RESET_PADS_BANK0, ///< Bank 0 GPIO pad controls
   pads_qspi = RESET_PADS_QSPI,   ///< QSPI pad controls
   pio0 = RESET_PIO0,             ///< PIO0
   pio1 = RESET_PIO1,             ///< PIO1
   pio2 = RESET_PIO2,             ///< PIO2
   pll_sys = RESET_PLL_SYS,       ///< System PLL
   pll_usb = RESET_PLL_USB,       ///< USB PLL
   pwm = RESET_PWM,               ///< PWM
   sha256 = RESET_SHA256,         ///< SHA-256 accelerator
   spi0 = RESET_SPI0,             ///< SPI0
   spi1 = RESET_SPI1,             ///< SPI1
   syscfg = RESET_SYSCFG,         ///< System configuration
   sysinfo = RESET_SYSINFO,       ///< System information
   tbman = RESET_TBMAN,           ///< Testbench manager
   timer0 = RESET_TIMER0,         ///< Timer 0
   timer1 = RESET_TIMER1,         ///< Timer 1
   trng = RESET_TRNG,             ///< True random number generator
   uart0 = RESET_UART0,           ///< UART0
   uart1 = RESET_UART1,           ///< UART1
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
concept valid_reset_block = std::to_underlying(Block) < ResetRegister{RESET_COUNT};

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
struct spi_reset_block;

template <>
struct spi_reset_block<0> : std::integral_constant<ResetBlock, ResetBlock::spi0>
{
};

template <>
struct spi_reset_block<1> : std::integral_constant<ResetBlock, ResetBlock::spi1>
{
};

/**
 * @brief The RESETS block bit of an SPI instance.
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
inline constexpr auto spi_reset_block_v = spi_reset_block<Index>::value;

/**
 * @brief Gets the RESETS block bit of an I2C instance.
 *
 * Only I2C0 and I2C1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
struct i2c_reset_block;

template <>
struct i2c_reset_block<0> : std::integral_constant<ResetBlock, ResetBlock::i2c0>
{
};

template <>
struct i2c_reset_block<1> : std::integral_constant<ResetBlock, ResetBlock::i2c1>
{
};

/**
 * @brief The RESETS block bit of an I2C instance.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
inline constexpr auto i2c_reset_block_v = i2c_reset_block<Index>::value;

} // namespace picocpp
