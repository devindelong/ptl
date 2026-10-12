/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/spi/basic_spi.hpp"

#include <algorithm>
#include <cstdint>

namespace
{
// prescale is CPSDVSR
constexpr auto PRESCALE_MIN = std::uint32_t{2};
constexpr auto PRESCALE_MAX = std::uint32_t{254};
// postdiv is SCR + 1
constexpr auto SCR_MAX = std::uint32_t{255};
constexpr auto POSTDIV_MAX = SCR_MAX + 1;

} // namespace

namespace picocpp
{

auto BasicSpi::calc_baudrate_dividers_(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
   -> std::pair<std::uint32_t, std::uint32_t>
{
   assert((baudrate >= clock_freq / (PRESCALE_MAX * POSTDIV_MAX)) && (baudrate <= freq_in / 2u));

   auto clock_freq_64 = static_cast<std::uint64_t>(clock_freq);
   auto baud_rate_64 = static_cast<std::uint64_t>(baudrate);

   // Calculate the prescale.
   auto prescale = static_cast<std::uint32_t>(clock_freq_64 / (POSTDIV_MAX * baud_rate_64) + 1);
   prescale += prescale & 1; // Make p even if it is odd.
   prescale = std::clamp(prescale, PRESCALE_MIN, PRESCALE_MAX);

   // Calculate SCR.
   auto scr = static_cast<std::uint32_t>(clock_freq_64 / ((baud_rate_64 + 1) * prescale));
   scr = std::min(scr, SCR_MAX);

   return {prescale, scr};
}

} // namespace picocpp
