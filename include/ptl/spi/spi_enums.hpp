/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <cstdint>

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

} // namespace ptl
