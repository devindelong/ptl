/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include <hardware/structs/i2c.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <ratio>
#include <utility>

namespace ptl
{

/**
 * @brief The I2C bus speeds. Each value is the fastest SCL frequency of that speed, in Hz.
 */
enum class I2cSpeed : std::uint32_t
{
   standard = 100'000,
   fast = 400'000,
   fast_plus = 1'000'000,
};

namespace i2c_timing
{

/**
 * @brief Timing limits for one bus speed, from the I2C-bus specification (NXP UM10204 rev. 7,
 * table 11).
 */
struct Limits
{
   std::uint32_t baudrate;                 ///< Fastest SCL frequency, in Hz.
   std::chrono::nanoseconds min_scl_low;   ///< tLOW: the shortest time SCL may stay low.
   std::chrono::nanoseconds min_scl_high;  ///< tHIGH: the shortest time SCL may stay high.
   std::chrono::nanoseconds max_fall_time; ///< tf: the longest SDA and SCL may take to fall.
};

inline constexpr auto standard = Limits{
   .baudrate = std::to_underlying(I2cSpeed::standard),
   .min_scl_low = std::chrono::nanoseconds{4'700},
   .min_scl_high = std::chrono::nanoseconds{4'000},
   .max_fall_time = std::chrono::nanoseconds{300},
};

inline constexpr auto fast = Limits{
   .baudrate = std::to_underlying(I2cSpeed::fast),
   .min_scl_low = std::chrono::nanoseconds{1'300},
   .min_scl_high = std::chrono::nanoseconds{600},
   .max_fall_time = std::chrono::nanoseconds{300},
};

inline constexpr auto fast_plus = Limits{
   .baudrate = std::to_underlying(I2cSpeed::fast_plus),
   .min_scl_low = std::chrono::nanoseconds{500},
   .min_scl_high = std::chrono::nanoseconds{260},
   .max_fall_time = std::chrono::nanoseconds{120},
};

// SCL is driven low for 3/5 of each period and left high for the other 2/5.
//
// The specification wants SCL low for longer than it is high, so an even split does not work:
// in fast mode the period is 2500 ns, half of that is 1250 ns, and tLOW must be at least 1300 ns.
// A 3/5 split is the simplest ratio that satisfies all three speeds:
//
//                period    low (3/5)   tLOW min    high (2/5)   tHIGH min
//    standard   10000 ns    6000 ns     4700 ns     4000 ns      4000 ns
//    fast        2500 ns    1500 ns     1300 ns     1000 ns       600 ns
//    fast plus   1000 ns     600 ns      500 ns      400 ns       260 ns
inline constexpr auto scl_low_numerator = std::uint32_t{3};
inline constexpr auto scl_low_denominator = std::uint32_t{5};

// Splits an SCL period into its low part. The high part is whatever is left.
template <typename T>
[[nodiscard]] constexpr auto scl_low(T period) noexcept -> T
{
   return period * scl_low_numerator / scl_low_denominator;
}

// Checks the table above: the split meets tLOW and tHIGH at a speed's fastest baud rate.
[[nodiscard]] constexpr auto split_meets(Limits limits) noexcept -> bool
{
   const auto period = std::chrono::nanoseconds{std::nano::den / limits.baudrate};
   const auto low = scl_low(period);
   const auto high = period - low;
   return low >= limits.min_scl_low and high >= limits.min_scl_high;
}

static_assert(split_meets(standard));
static_assert(split_meets(fast));
static_assert(split_meets(fast_plus));

// The fewest clk_sys cycles SCL may be low or high for. The hardware forces the low count up to
// 8 and the high count up to 6 (RP2350 datasheet, IC_FS_SCL_LCNT and IC_FS_SCL_HCNT). Like the
// pico-sdk, this uses 8 for both.
//
// The datasheet (section 12.2.14.1) also wants the low count above the spike filter length + 7
// and the high count above it + 5. Every set of counts that scl_counts() produces meets both.
inline constexpr auto min_scl_count = std::uint32_t{8};

// The most clk_sys cycles SCL may be low or high for: the count registers are 16 bits wide.
inline constexpr auto max_scl_count = std::uint32_t{I2C_IC_FS_SCL_LCNT_IC_FS_SCL_LCNT_BITS};
static_assert(max_scl_count == I2C_IC_FS_SCL_HCNT_IC_FS_SCL_HCNT_BITS);

// The spike filter ignores pulses shorter than 1/16 of the SCL low time, as the pico-sdk does.
// The filter length must be at least one cycle and has to fit its 8-bit register.
inline constexpr auto spike_filter_divisor = std::uint32_t{16};
inline constexpr auto min_spike_filter = std::uint32_t{1};
inline constexpr auto max_spike_filter = std::uint32_t{I2C_IC_FS_SPKLEN_IC_FS_SPKLEN_BITS};

// The hold may not be longer than the SCL low time less this many cycles (RP2350 datasheet,
// IC_SDA_HOLD).
inline constexpr auto sda_hold_margin = std::uint32_t{2};

// Converts a time to a whole number of clock cycles, rounding up so the time is never cut short:
//
//    cycles = clock_hz [cycles/s] * time [ns] / 1e9 [ns/s]
//
// The product needs 64 bits: 150 MHz * 300 ns is 4.5e10, which does not fit in 32.
[[nodiscard]] constexpr auto
cycles_for(std::uint32_t clock_hz, std::chrono::nanoseconds time) noexcept -> std::uint32_t
{
   const auto nanoseconds_per_second = static_cast<std::uint64_t>(std::nano::den);
   const auto product = std::uint64_t{clock_hz} * static_cast<std::uint64_t>(time.count());
   return static_cast<std::uint32_t>(product / nanoseconds_per_second) + 1;
}

// At 150 MHz a cycle is 6.67 ns, so the 300 ns hold is 45 cycles, plus one for rounding.
static_assert(cycles_for(150'000'000, standard.max_fall_time) == 46);
static_assert(cycles_for(150'000'000, fast_plus.max_fall_time) == 19);

// The hardware makes each SCL phase longer than its programmed count (RP2350 datasheet, section
// 12.2.14.1):
//
//    low  = low count + 1                           cycles
//    high = high count + spike filter length + 7    cycles
//
// The extra high cycles are the SCL input filter delay and internal latency. The time SCL takes
// to rise and fall on the bus adds a little more, which depends on the board and is not counted.
inline constexpr auto scl_low_extra_cycles = std::uint32_t{1};
inline constexpr auto scl_high_extra_cycles = std::uint32_t{7};

// Works out the SCL frequency the hardware produces from its programmed counts:
//
//    period = (low + 1) + (high + spike_filter + 7)   cycles
//    rate   = clock_hz / period
[[nodiscard]] constexpr auto actual_baudrate(
   std::uint32_t clock_hz,
   std::uint32_t low,
   std::uint32_t high,
   std::uint32_t spike_filter) noexcept -> std::uint32_t
{
   const auto low_cycles = low + scl_low_extra_cycles;
   const auto high_cycles = high + spike_filter + scl_high_extra_cycles;
   return clock_hz / (low_cycles + high_cycles);
}

// The values to program for one SCL period.
struct SclCounts
{
   std::uint32_t low;          ///< IC_FS_SCL_LCNT.
   std::uint32_t high;         ///< IC_FS_SCL_HCNT.
   std::uint32_t spike_filter; ///< IC_FS_SPKLEN.
};

// Works out the counts that make one SCL period last exactly `period` clock cycles on the bus.
//
// The period is split 3/5 low and 2/5 high, and then the cycles the hardware adds by itself are
// taken off each part, so that they are not counted twice:
//
//    low count    = low cycles  - 1
//    spike filter = low count / 16
//    high count   = high cycles - spike filter - 7
//
// Returns nothing if a count would not fit its register: the period is too short when the
// clock is too slow for the baud rate, and too long when the baud rate is too slow for the
// 16-bit counts.
[[nodiscard]] constexpr auto scl_counts(std::uint32_t period) noexcept -> std::optional<SclCounts>
{
   const auto low_cycles = scl_low(period);
   const auto high_cycles = period - low_cycles;

   if (low_cycles < min_scl_count + scl_low_extra_cycles)
   {
      return std::nullopt;
   }
   const auto low = low_cycles - scl_low_extra_cycles;

   const auto spike_filter =
      std::clamp(low / spike_filter_divisor, min_spike_filter, max_spike_filter);

   const auto high_extra_cycles = spike_filter + scl_high_extra_cycles;
   if (high_cycles < min_scl_count + high_extra_cycles)
   {
      return std::nullopt;
   }
   const auto high = high_cycles - high_extra_cycles;

   if (low > max_scl_count or high > max_scl_count)
   {
      return std::nullopt;
   }
   return SclCounts{.low = low, .high = high, .spike_filter = spike_filter};
}

// A 400 kHz request at 150 MHz is a period of 375 cycles: 225 low and 150 high. The counts are
// 225 - 1 = 224 low, a spike filter of 224 / 16 = 14, and 150 - 14 - 7 = 129 high. The hardware
// adds its cycles back, giving 225 + 150 = 375 cycles, which is exactly 400 kHz.
static_assert(scl_counts(375).has_value());
static_assert(scl_counts(375)->low == 224);
static_assert(scl_counts(375)->spike_filter == 14);
static_assert(scl_counts(375)->high == 129);
static_assert(actual_baudrate(150'000'000, 224, 129, 14) == 400'000);

} // namespace i2c_timing

} // namespace ptl
