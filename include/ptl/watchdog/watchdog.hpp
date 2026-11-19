/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/register/atomic.hpp"

#include <hardware/structs/psm.h>
#include <hardware/structs/watchdog.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace ptl
{

/**
 * @brief Why the watchdog last reset the chip.
 */
enum class WatchdogReason : std::uint8_t
{
   none,    ///< The watchdog did not cause the last reset
   timeout, ///< The countdown reached zero because the watchdog was not fed
   forced,  ///< Software forced the reset, for example with Watchdog::reboot()
};

/**
 * @brief Interface to the watchdog timer.
 *
 * All members are static. Once enabled, the watchdog counts down and resets the chip unless
 * feed() is called before it reaches zero:
 *
 * @code
 * ptl::Watchdog::enable(std::chrono::milliseconds{500});
 *
 * while (true)
 * {
 *    do_work();
 *    ptl::Watchdog::feed();
 * }
 * @endcode
 *
 * The watchdog counts ticks from the watchdog tick generator, which the SDK runtime starts at
 * 1 MHz on both RP2040 and RP2350, so one tick is one microsecond.
 *
 * Enabling the watchdog also writes a marker to scratch register 4, the same one the SDK's
 * watchdog_enable() writes, so caused_reboot() can tell a watchdog reset from a reboot the bootrom
 * starts through the watchdog (for example after a UF2 is copied to the BOOTSEL drive).
 */
class Watchdog
{
#if PICO_RP2040
   // The RP2040 watchdog counts down by two each tick (erratum RP2040-E1).
   static constexpr auto counts_per_tick_ = std::uint32_t{2};
#else
   static constexpr auto counts_per_tick_ = std::uint32_t{1};
#endif

   // Written to scratch register 4 by enable(). Matches WATCHDOG_NON_REBOOT_MAGIC in the SDK, so
   // watchdog_enable_caused_reboot() agrees with caused_reboot().
   static constexpr auto enabled_marker_ = std::uint32_t{0x6ab7'3121};

   // The CTRL bits that pause the countdown while a debugger halts a core or JTAG is active.
   static constexpr auto pause_bits_ =
      WATCHDOG_CTRL_PAUSE_DBG0_BITS | WATCHDOG_CTRL_PAUSE_DBG1_BITS | WATCHDOG_CTRL_PAUSE_JTAG_BITS;

public:
   /// The watchdog's time unit. One tick of the watchdog tick generator.
   using duration = std::chrono::microseconds;

   /// The longest timeout the countdown can hold: about 8.4 s on RP2040, 16.8 s on RP2350.
   static constexpr auto max_timeout = duration{WATCHDOG_LOAD_BITS / counts_per_tick_};

   /// The number of scratch registers free for the program. The bootrom uses the other four.
   static constexpr auto num_scratch = std::size_t{4};

   // ------------------------------------------------------------------------------------
   // Enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Starts the countdown. The chip resets unless feed() is called within the timeout.
    *
    * A watchdog reset resets everything except the oscillators (ROSC and XOSC), as the SDK does.
    *
    * @param timeout The time allowed between feeds. Clamped to [0, max_timeout]; zero resets the
    * chip right away.
    * @param pause_on_debug True to pause the countdown while a debugger has halted a core, so
    * stepping through code does not trigger a reset.
    */
   static auto enable(duration timeout, bool pause_on_debug = true) noexcept -> void
   {
      // Stop the countdown while it is reconfigured.
      disable();

      watchdog_hw->scratch[4] = enabled_marker_;
      select_reset_blocks_();
      write_register_masked(watchdog_hw->ctrl, pause_on_debug ? pause_bits_ : 0u, pause_bits_);

      const auto clamped = std::clamp(timeout, duration::zero(), max_timeout);
      load_ = static_cast<std::uint32_t>(clamped.count()) * counts_per_tick_;
      feed();

      atomic_register_set(watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
   }

   /**
    * @brief Stops the countdown. The chip will not be reset until enable() is called again.
    */
   static auto disable() noexcept -> void
   {
      atomic_register_clear(watchdog_hw->ctrl, WATCHDOG_CTRL_ENABLE_BITS);
   }

   /**
    * @brief Checks whether the countdown is running.
    * @return True if the watchdog is enabled.
    */
   [[nodiscard]] static auto is_enabled() noexcept -> bool
   {
      return static_cast<bool>(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Countdown
   // ------------------------------------------------------------------------------------

   /**
    * @brief Restarts the countdown from the timeout given to enable().
    */
   static auto feed() noexcept -> void { watchdog_hw->load = load_; }

   /**
    * @brief Gets the time left before the watchdog resets the chip.
    * @return The time left. Not meaningful while the watchdog is disabled.
    */
   [[nodiscard]] static auto remaining() noexcept -> duration
   {
      return duration{(watchdog_hw->ctrl & WATCHDOG_CTRL_TIME_BITS) / counts_per_tick_};
   }

   // ------------------------------------------------------------------------------------
   // Reboot
   // ------------------------------------------------------------------------------------

   /**
    * @brief Resets the chip right away through the watchdog.
    *
    * After the reset, reason() returns WatchdogReason::forced and caused_reboot() returns true.
    */
   [[noreturn]] static auto reboot() noexcept -> void
   {
      disable();
      watchdog_hw->scratch[4] = enabled_marker_;
      select_reset_blocks_();
      atomic_register_set(watchdog_hw->ctrl, WATCHDOG_CTRL_TRIGGER_BITS);

      // The reset happens a few cycles after the trigger; wait for it.
      while (true)
      {
      }
   }

   /**
    * @brief Gets why the watchdog last reset the chip, according to the REASON register.
    *
    * REASON is also set when the bootrom reboots through the watchdog, for example after a UF2 is
    * copied to the BOOTSEL drive. Use caused_reboot() to rule that out.
    *
    * On RP2350, a debugger warm reset of either core (SYSRESETREQ or hartreset) clears REASON. So
    * when a debugger resets the chip after a watchdog reset, this returns WatchdogReason::none.
    *
    * @return The reason, or WatchdogReason::none if the last reset was not from the watchdog.
    */
   [[nodiscard]] static auto reason() noexcept -> WatchdogReason
   {
      const auto bits = watchdog_hw->reason;
      if (bits & WATCHDOG_REASON_TIMER_BITS)
      {
         return WatchdogReason::timeout;
      }
      if (bits & WATCHDOG_REASON_FORCE_BITS)
      {
         return WatchdogReason::forced;
      }
      return WatchdogReason::none;
   }

   /**
    * @brief Checks whether this program's watchdog caused the last reset.
    *
    * True if the watchdog reset the chip after enable() or reboot() was called, and false after a
    * power-on or RUN-pin reset or a reboot the bootrom started.
    *
    * On RP2350 this is also false after a debugger warm reset, because that clears REASON; see
    * reason().
    *
    * @return True if the last reset came from enable() timing out or from reboot().
    */
   [[nodiscard]] static auto caused_reboot() noexcept -> bool
   {
      return reason() != WatchdogReason::none and watchdog_hw->scratch[4] == enabled_marker_;
   }

   // ------------------------------------------------------------------------------------
   // Scratch
   // ------------------------------------------------------------------------------------

   /**
    * @brief Gets a scratch register, which keeps its value through a watchdog reset.
    *
    * Only registers 0 to 3 are available; the bootrom uses 4 to 7. All are cleared by a power-on
    * or RUN-pin reset.
    *
    * @tparam N The scratch register, from 0 to num_scratch - 1.
    * @return The register.
    */
   template <std::size_t N>
      requires(N < num_scratch)
   [[nodiscard]] static auto scratch() noexcept -> io_rw_32&
   {
      return watchdog_hw->scratch[N];
   }

private:
   // Makes a watchdog reset reset everything apart from the oscillators. PSM is the power-on state
   // machine, which sequences resets across the chip.
   static auto select_reset_blocks_() noexcept -> void
   {
      constexpr auto oscillators = PSM_WDSEL_ROSC_BITS | PSM_WDSEL_XOSC_BITS;
      atomic_register_set(psm_hw->wdsel, PSM_WDSEL_BITS & ~oscillators);
   }

   // The LOAD value for the timeout given to enable(). LOAD is write-only, so it is kept here for
   // feed().
   inline static auto load_ = std::uint32_t{0};
};

} // namespace ptl
