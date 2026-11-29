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
#include "ptl/register/atomic.hpp"
#include "ptl/system.hpp"
#include "ptl/timer/timer_enums.hpp"

#include <hardware/structs/timer.h>

#include <cstddef>
#include <cstdint>
#include <expected>

namespace ptl
{

/**
 * @brief Checks if an alarm number is within the valid range.
 * @tparam Alarm The alarm number.
 */
template <std::size_t Alarm>
concept valid_timer_alarm = Alarm < system::num_alarms;

/**
 * @brief Register-level interface to a timer block.
 *
 * All members are static. This touches only the timer registers. Anything that needs another
 * block, such as RESETS, belongs in a derived class such as Timer.
 *
 * The timer is a 64-bit counter that counts up once per tick (once per microsecond, as the SDK
 * sets up the TICKS block) and never wraps in practice. Each of its four alarms compares against
 * the low 32 bits of the counter, so an alarm can be at most about 71 minutes ahead.
 *
 * @tparam Address The base address of the timer register block.
 */
template <std::uintptr_t Address>
class BasicTimer
{
public:
   /// The number of alarms on each timer.
   static constexpr auto num_alarms = system::num_alarms;

   /// The longest delay set_alarm_after() accepts: 2^31 - 1 ticks, about 35 minutes at 1 MHz.
   /// Alarms compare 32 bits, so a target further ahead would look like one in the past.
   static constexpr auto max_alarm_delay = std::uint32_t{0x7FFF'FFFF};

   /**
    * @brief A type that holds a value on success or a TimerError on failure.
    */
   template <typename T>
   using Expected = std::expected<T, TimerError>;

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The timer register struct.
    */
   [[nodiscard]] static auto hw() noexcept -> timer_hw_t&
   {
      return *reinterpret_cast<timer_hw_t*>(Address);
   }

   /**
    * @brief Gets the base address of the timer register block.
    * @return The base address.
    */
   [[nodiscard]] static consteval auto hardware_address() noexcept -> std::uint32_t
   {
      return Address;
   }

   // ------------------------------------------------------------------------------------
   // Counter
   // ------------------------------------------------------------------------------------

   /**
    * @brief Reads the 64-bit counter.
    *
    * Reads the raw registers, retrying if the low half wraps between reads, so it is safe to
    * call from both cores and from interrupts at the same time.
    *
    * @return The count, in ticks (microseconds as the SDK sets up the TICKS block).
    */
   [[nodiscard]] static auto now() noexcept -> std::uint64_t
   {
      // The counter is 64 bits but can only be read 32 bits at a time, and it keeps counting
      // between the reads. If the low half rolls over (carrying into the high half) in that gap,
      // the two halves come from either side of the rollover, and the result is off by 2^32
      // ticks, about 71 minutes.
      //
      // So the high half is read before and after the low half. If it is the same both times, no
      // rollover happened in between and the halves belong together. If it changed, try again
      // with the new high half. A rollover only happens every 71 minutes, so this almost always
      // returns on the first pass and never needs more than two.
      //
      // The latched TIMELR/TIMEHR registers avoid the retry, but the latch is shared: a read from
      // the other core or an interrupt in between spoils it (RP2350 datasheet 12.8.4.1). These
      // raw registers do not latch, which is what makes this safe from anywhere.
      auto high = hw().timerawh;
      while (true)
      {
         const auto low = hw().timerawl;
         const auto next_high = hw().timerawh;
         if (high == next_high)
         {
            return (std::uint64_t{high} << 32) | low;
         }
         high = next_high;
      }
   }

   /**
    * @brief Reads the low 32 bits of the counter, which is what the alarms compare against.
    * @return The low 32 bits of the count. Wraps about every 71 minutes at 1 MHz.
    */
   [[nodiscard]] static auto now_low() noexcept -> std::uint32_t { return hw().timerawl; }

   /**
    * @brief Sets the counter.
    *
    * Changing the counter of a timer the SDK uses (TIMER0) breaks sleep_ms() and other SDK
    * timing. Pending alarms compare against the new count.
    *
    * @param count The new count.
    */
   static auto set_count(std::uint64_t count) noexcept -> void
   {
      // The low half is held until the high half is written, then both change together.
      hw().timelw = static_cast<std::uint32_t>(count);
      hw().timehw = static_cast<std::uint32_t>(count >> 32);
   }

   /**
    * @brief Waits until a number of ticks have passed.
    * @param ticks The number of ticks to wait (microseconds as the SDK sets up the TICKS block).
    */
   static auto busy_wait(std::uint64_t ticks) noexcept -> void { busy_wait_until(now() + ticks); }

   /**
    * @brief Waits until the counter reaches a value.
    * @param count The count to wait for. Returns at once if it has already passed.
    */
   static auto busy_wait_until(std::uint64_t count) noexcept -> void
   {
      while (now() < count)
      {
      }
   }

   /**
    * @brief Stops the counter. Alarms stop with it.
    */
   static auto pause() noexcept -> void { hw().pause = TIMER_PAUSE_BITS; }

   /**
    * @brief Starts the counter again after pause().
    */
   static auto resume() noexcept -> void { hw().pause = TIMER_PAUSE_RESET; }

   /**
    * @brief Checks whether the counter is paused.
    * @return True if the PAUSE bit is set.
    */
   [[nodiscard]] static auto paused() noexcept -> bool
   {
      return static_cast<bool>(hw().pause & TIMER_PAUSE_BITS);
   }

   /**
    * @brief Stops the counter while a debugger halts either core. On at reset.
    */
   static auto enable_debug_pause() noexcept -> void
   {
      atomic_register_set(hw().dbgpause, TIMER_DBGPAUSE_DBG0_BITS | TIMER_DBGPAUSE_DBG1_BITS);
   }

   /**
    * @brief Keeps the counter running while a debugger halts a core.
    */
   static auto disable_debug_pause() noexcept -> void
   {
      atomic_register_clear(hw().dbgpause, TIMER_DBGPAUSE_DBG0_BITS | TIMER_DBGPAUSE_DBG1_BITS);
   }

#if PICO_RP2350
   /**
    * @brief Sets what the counter counts (RP2350 only).
    *
    * The SDK expects TimerSource::tick, the reset state, on TIMER0.
    *
    * @param source Ticks from the TICKS block, or clk_sys cycles.
    */
   static auto set_source(TimerSource source) noexcept -> void
   {
      hw().source = static_cast<std::uint32_t>(source == TimerSource::clk_sys);
   }

   /**
    * @brief Gets what the counter counts (RP2350 only).
    * @return The source.
    */
   [[nodiscard]] static auto source() noexcept -> TimerSource
   {
      return (hw().source & TIMER_SOURCE_CLK_SYS_BITS) ? TimerSource::clk_sys : TimerSource::tick;
   }

   /**
    * @brief Locks the timer, ignoring every later register write until it is reset (RP2350
    * only).
    *
    * The counter and armed alarms keep running. Interrupts can still be acknowledged.
    */
   static auto lock() noexcept -> void { hw().locked = TIMER_LOCKED_BITS; }

   /**
    * @brief Checks whether the timer is locked (RP2350 only).
    * @return True if the LOCKED bit is set.
    */
   [[nodiscard]] static auto locked() noexcept -> bool
   {
      return static_cast<bool>(hw().locked & TIMER_LOCKED_BITS);
   }
#endif // PICO_RP2350

   // ------------------------------------------------------------------------------------
   // Alarms
   //
   // An alarm fires when the low 32 bits of the counter equal its target: it disarms itself
   // and sets its interrupt flag. A target that has already passed would not fire until the
   // low half wraps about 71 minutes later, so set_alarm() checks for that.
   //
   // The SDK's default alarm pool, used by add_alarm_in_ms() and similar, owns alarm 3 of
   // TIMER0.
   //
   // Each alarm has its own interrupt line, Timer::alarm_irq<Alarm>. Install a handler on it
   // with ptl::Irq, then enable_alarm_interrupt(). The flag stays set until clear_alarm(), so
   // the handler must clear it, or it runs again as soon as it returns.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Arms an alarm to fire when the low 32 bits of the counter reach a target.
    *
    * If the target has already passed, the alarm is disarmed and this returns an error, unless
    * it fired on the way.
    *
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @param target The low 32 bits of the count to fire at.
    * @return Nothing if the alarm is armed or has already fired, or
    * TimerError::alarm_target_passed.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto set_alarm(std::uint32_t target) noexcept -> Expected<void>
   {
      // Writing the target arms the alarm.
      hw().alarm[Alarm] = target;

      // Read the time before the armed flag: if the time is past the target and the alarm is
      // still armed afterwards, the match was missed.
      const auto elapsed = static_cast<std::int32_t>(now_low() - target);
      if (elapsed > 0 and alarm_armed<Alarm>())
      {
         disarm_alarm<Alarm>();
         // It may have fired between the two reads.
         if (not alarm_fired<Alarm>())
         {
            return std::unexpected{TimerError::alarm_target_passed};
         }
      }
      return {};
   }

   /**
    * @brief Arms an alarm to fire after a number of ticks.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @param ticks The number of ticks from now, in the range [1, max_alarm_delay].
    * @return Nothing if the alarm is armed or has already fired. Otherwise
    * TimerError::invalid_delay if @p ticks is out of range, without touching the alarm, or
    * TimerError::alarm_target_passed if the target passed before it could be armed.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto set_alarm_after(std::uint32_t ticks) noexcept -> Expected<void>
   {
      if (ticks == 0 or ticks > max_alarm_delay)
      {
         return std::unexpected{TimerError::invalid_delay};
      }
      return set_alarm<Alarm>(now_low() + ticks);
   }

   /**
    * @brief Disarms an alarm so it does not fire. Its interrupt flag is not cleared.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto disarm_alarm() noexcept -> void
   {
      // ARMED bits are cleared by writing 1.
      hw().armed = alarm_bit_<Alarm>;
   }

   /**
    * @brief Checks whether an alarm is armed.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @return True if armed and not yet fired.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   [[nodiscard]] static auto alarm_armed() noexcept -> bool
   {
      return static_cast<bool>(hw().armed & alarm_bit_<Alarm>);
   }

   /**
    * @brief Gets the target of an alarm.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @return The low 32 bits of the count it fires, or fired, at.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   [[nodiscard]] static auto alarm_target() noexcept -> std::uint32_t
   {
      return hw().alarm[Alarm];
   }

   /**
    * @brief Checks whether an alarm has fired since its flag was last cleared, whether or not its
    * interrupt is enabled.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @return True if the alarm's raw interrupt flag is set.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   [[nodiscard]] static auto alarm_fired() noexcept -> bool
   {
      return static_cast<bool>(hw().intr & alarm_bit_<Alarm>);
   }

   /**
    * @brief Clears an alarm's interrupt flag. An interrupt handler must do this before returning.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto clear_alarm() noexcept -> void
   {
      // INTR bits are cleared by writing 1.
      hw().intr = alarm_bit_<Alarm>;
   }

   /**
    * @brief Raises the alarm's interrupt line (Timer::alarm_irq) when it fires.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto enable_alarm_interrupt() noexcept -> void
   {
      atomic_register_set(hw().inte, alarm_bit_<Alarm>);
   }

   /**
    * @brief Stops raising the alarm's interrupt line.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto disable_alarm_interrupt() noexcept -> void
   {
      atomic_register_clear(hw().inte, alarm_bit_<Alarm>);
   }

   /**
    * @brief Checks whether an alarm's interrupt is enabled.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @return True if the alarm's INTE bit is set.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   [[nodiscard]] static auto alarm_interrupt_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().inte & alarm_bit_<Alarm>);
   }

   /**
    * @brief Checks whether an alarm is raising its interrupt line now: fired with its interrupt
    * enabled, or forced.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    * @return True if the alarm's INTS bit is set.
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   [[nodiscard]] static auto alarm_interrupt_pending() noexcept -> bool
   {
      return static_cast<bool>(hw().ints & alarm_bit_<Alarm>);
   }

   /**
    * @brief Raises an alarm's interrupt line as if it had fired, for testing a handler.
    *
    * The line stays raised until unforce_alarm_interrupt(), whether or not the alarm's interrupt
    * is enabled; clear_alarm() does not lower it. A handler that can see a forced interrupt must
    * unforce it before returning, or it runs again straight away.
    *
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto force_alarm_interrupt() noexcept -> void
   {
      atomic_register_set(hw().intf, alarm_bit_<Alarm>);
   }

   /**
    * @brief Stops forcing an alarm's interrupt line.
    * @tparam Alarm The alarm number, in the range [0, num_alarms).
    */
   template <std::size_t Alarm>
      requires valid_timer_alarm<Alarm>
   static auto unforce_alarm_interrupt() noexcept -> void
   {
      atomic_register_clear(hw().intf, alarm_bit_<Alarm>);
   }

private:
   // An alarm's bit in ARMED, INTR, INTE, INTF and INTS.
   template <std::size_t Alarm>
   static constexpr auto alarm_bit_ = std::uint32_t{1} << Alarm;
};

/// Aliases for the register-level interface of each Timer instance.
using BasicTimer0 = BasicTimer<TimerHardwareAddress_v<0>>;
#if NUM_GENERIC_TIMERS > 1 // TIMER1 exists only on RP2350.
using BasicTimer1 = BasicTimer<TimerHardwareAddress_v<1>>;
#endif // NUM_GENERIC_TIMERS > 1

} // namespace ptl
