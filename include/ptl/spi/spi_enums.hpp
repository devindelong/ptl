/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/platform_defs.h>
#include <hardware/regs/spi.h>

#include <cstdint>
#include <utility>

namespace ptl
{

/**
 * @brief High/low idle state of the clock.
 */
enum class SpiClockPolarity : std::uint8_t
{
   idle_low = 0,
   idle_high = 1,
};

/**
 * @brief Capture data on first or second clock edge.
 */
enum class SpiClockPhase : std::uint8_t
{
   first_edge = 0,
   second_edge = 1,
};

/**
 * @brief The role an SPI block plays on the bus.
 */
enum class SpiMode : std::uint8_t
{
   controller, ///< Master
   peripheral  ///< Slave
};

/**
 * @brief The SPI block's interrupt sources. Combine them with |.
 *
 * All four are ORed into the SPI's one interrupt line (Spi::irq).
 *
 * The RP2040 and RP2350 datasheets describe the receive interrupt as "Receive FIFO half full or
 * less", which cannot be right: it would be raised with the FIFO empty. Measured on an RP2350 in
 * loopback, it is raised with 4 or more entries in the 8-entry RX FIFO, and transmit with 4 or
 * fewer in the TX FIFO, as the comments below say.
 */
enum class SpiInterrupt : std::uint8_t
{
   none = 0,                                 ///< No sources
   receive_overrun = SPI_SSPIMSC_RORIM_BITS, ///< Data arrived while the RX FIFO was full
   receive_timeout = SPI_SSPIMSC_RTIM_BITS,  ///< RX FIFO not empty and not read for a while
   receive = SPI_SSPIMSC_RXIM_BITS,          ///< RX FIFO half full or more
   transmit = SPI_SSPIMSC_TXIM_BITS,         ///< TX FIFO half empty or less
   all = receive_overrun | receive_timeout | receive | transmit, ///< Every source
};

[[nodiscard]] constexpr auto operator|(SpiInterrupt lhs, SpiInterrupt rhs) noexcept -> SpiInterrupt
{
   return static_cast<SpiInterrupt>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator&(SpiInterrupt lhs, SpiInterrupt rhs) noexcept -> SpiInterrupt
{
   return static_cast<SpiInterrupt>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

} // namespace ptl
