/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/regs/addressmap.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ptl
{

/**
 * @brief Gets the register block base address of an SPI instance.
 *
 * Only SPI0 and SPI1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
struct SpiHardwareAddress;

template <>
struct SpiHardwareAddress<0> : std::integral_constant<std::uintptr_t, SPI0_BASE>
{
};

template <>
struct SpiHardwareAddress<1> : std::integral_constant<std::uintptr_t, SPI1_BASE>
{
};

/**
 * @brief The register block base address of an SPI instance.
 * @tparam Index The SPI instance number.
 */
template <std::size_t Index>
inline constexpr auto SpiHardwareAddress_v = SpiHardwareAddress<Index>::value;

/**
 * @brief Gets the register block base address of an I2C instance.
 *
 * Only I2C0 and I2C1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
struct I2cHardwareAddress;

template <>
struct I2cHardwareAddress<0> : std::integral_constant<std::uintptr_t, I2C0_BASE>
{
};

template <>
struct I2cHardwareAddress<1> : std::integral_constant<std::uintptr_t, I2C1_BASE>
{
};

/**
 * @brief The register block base address of an I2C instance.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
inline constexpr auto I2cHardwareAddress_v = I2cHardwareAddress<Index>::value;

/**
 * @brief Gets the register block base address of a UART instance.
 *
 * Only UART0 and UART1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The UART instance number.
 */
template <std::size_t Index>
struct UartHardwareAddress;

template <>
struct UartHardwareAddress<0> : std::integral_constant<std::uintptr_t, UART0_BASE>
{
};

template <>
struct UartHardwareAddress<1> : std::integral_constant<std::uintptr_t, UART1_BASE>
{
};

/**
 * @brief The register block base address of a UART instance.
 * @tparam Index The UART instance number.
 */
template <std::size_t Index>
inline constexpr auto UartHardwareAddress_v = UartHardwareAddress<Index>::value;

/**
 * @brief Gets the register block base address of an ADC instance.
 *
 * There is only one ADC, so only index 0 is specialized and any other index fails to compile.
 *
 * @tparam Index The ADC instance number.
 */
template <std::size_t Index>
struct AdcHardwareAddress;

template <>
struct AdcHardwareAddress<0> : std::integral_constant<std::uintptr_t, ADC_BASE>
{
};

/**
 * @brief The register block base address of an ADC instance.
 * @tparam Index The ADC instance number.
 */
template <std::size_t Index>
inline constexpr auto AdcHardwareAddress_v = AdcHardwareAddress<Index>::value;

/**
 * @brief Gets the register block base address of a timer instance.
 *
 * RP2040 has one timer (index 0) and RP2350 has two (TIMER0 and TIMER1). Any other index fails
 * to compile.
 *
 * @tparam Index The timer instance number.
 */
template <std::size_t Index>
struct TimerHardwareAddress;

#if PICO_RP2040
template <>
struct TimerHardwareAddress<0> : std::integral_constant<std::uintptr_t, TIMER_BASE>
{
};
#endif // PICO_RP2040

#if PICO_RP2350
template <>
struct TimerHardwareAddress<0> : std::integral_constant<std::uintptr_t, TIMER0_BASE>
{
};

template <>
struct TimerHardwareAddress<1> : std::integral_constant<std::uintptr_t, TIMER1_BASE>
{
};
#endif // PICO_RP2350

/**
 * @brief The register block base address of a timer instance.
 * @tparam Index The timer instance number.
 */
template <std::size_t Index>
inline constexpr auto TimerHardwareAddress_v = TimerHardwareAddress<Index>::value;

/**
 * @brief Gets the register block base address of a PIO instance.
 *
 * PIO0 and PIO1 are specialized on every chip, and PIO2 on RP2350, so any other index fails to
 * compile.
 *
 * @tparam Index The PIO instance number.
 */
template <std::size_t Index>
struct PioHardwareAddress;

template <>
struct PioHardwareAddress<0> : std::integral_constant<std::uintptr_t, PIO0_BASE>
{
};

template <>
struct PioHardwareAddress<1> : std::integral_constant<std::uintptr_t, PIO1_BASE>
{
};

#if PICO_RP2350
template <>
struct PioHardwareAddress<2> : std::integral_constant<std::uintptr_t, PIO2_BASE>
{
};
#endif // PICO_RP2350

/**
 * @brief The register block base address of a PIO instance.
 * @tparam Index The PIO instance number.
 */
template <std::size_t Index>
inline constexpr auto PioHardwareAddress_v = PioHardwareAddress<Index>::value;

} // namespace ptl
