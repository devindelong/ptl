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
 * @brief Why a timer operation failed.
 */
enum class TimerError : std::uint8_t
{
   alarm_target_passed, ///< The alarm's target had already passed, so it was disarmed unfired
   invalid_delay,       ///< The delay was 0, or too long (2^31 ticks or more) for the alarm
};

#if PICO_RP2350
/**
 * @brief What a timer counts (RP2350 only; the RP2040 timer always counts ticks).
 */
enum class TimerSource : std::uint8_t
{
   tick = 0,    ///< One count per tick from the TICKS block; 1 MHz as the SDK sets it up
   clk_sys = 1, ///< One count per clk_sys cycle
};
#endif // PICO_RP2350

} // namespace ptl
