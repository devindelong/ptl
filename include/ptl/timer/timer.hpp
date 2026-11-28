/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/register/address.hpp"
#include "ptl/resets/resets.hpp"
#include "ptl/system.hpp"
#include "ptl/timer/basic_timer.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace ptl
{

/**
 * @brief Checks if the timer index is within the valid range.
 * @tparam Index The timer instance number.
 */
template <std::size_t Index>
concept valid_timer_index = std::cmp_less(Index, system::num_generic_timers);

/**
 * @brief A timer.
 *
 * Adds the parts that need other blocks (RESETS and the interrupt numbers) to the register-level
 * interface in BasicTimer. The SDK starts every timer's tick at 1 MHz at boot, so no init() is
 * needed before use.
 *
 * The SDK uses TIMER0 for sleep_ms(), time_us_64() and chrono::AbsoluteClock, and alarm 3 of
 * TIMER0 for its default alarm pool. Use Timer<1> (RP2350) for your own alarms, or the other
 * alarms of Timer<0>, and do not reset, pause or set the count of Timer<0>.
 *
 * @code
 * using Timer = ptl::Timer<1>;
 *
 * const auto start = Timer::now();
 * Timer::set_alarm_after<0>(500'000);  // 500 ms
 * while (not Timer::alarm_fired<0>())
 *    ;
 * Timer::clear_alarm<0>();
 * @endcode
 *
 * @tparam Index The timer instance number (0 for TIMER0, 1 for TIMER1 on RP2350).
 */
template <std::size_t Index>
   requires valid_timer_index<Index>
class Timer : public BasicTimer<TimerHardwareAddress_v<Index>>
{
   // The register-level timer interface this builds on.
   using Base = BasicTimer<TimerHardwareAddress_v<Index>>;
   using Reset = TimerReset<Index>;

public:
   /**
    * @brief The interrupt number an alarm raises.
    *
    * Each timer has one interrupt per alarm, numbered from 0 for TIMER0's alarm 0 on both chips.
    *
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static constexpr auto alarm_irq = static_cast<std::uint32_t>(Index * Base::num_alarms + Alarm);

   /**
    * @brief Resets the timer: the count goes to 0 and every alarm is disarmed.
    *
    * Never do this to Timer<0>; the SDK's timing depends on it.
    */
   static auto restart() noexcept -> void { Reset::restart(); }

   /**
    * @brief Holds the timer in reset, stopping it.
    *
    * Never do this to Timer<0>; the SDK's timing depends on it.
    */
   static auto deinit() noexcept -> void { Reset::hold(); }
};

/// Aliases for each Timer instance.
using Timer0 = Timer<0>;
#if NUM_GENERIC_TIMERS > 1 // TIMER1 exists only on RP2350.
using Timer1 = Timer<1>;
#endif // NUM_GENERIC_TIMERS > 1

} // namespace ptl
