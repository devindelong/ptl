/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#include "picocpp/Spi.hpp"

#include "hardware/clocks.h"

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

// -----------------------------------------------------------------------------
// SpiScopedDisabler
// -----------------------------------------------------------------------------

class SpiScopedDisabler
{
 public:
   [[nodiscard]] explicit SpiScopedDisabler(spi_inst_t* instance) noexcept
       : register_{spi_get_hw(instance)}
   {
      disable_();
   }
   [[nodiscard]] explicit SpiScopedDisabler(spi_hw_t* instance) noexcept : register_{instance}
   {
      disable_();
   }

   ~SpiScopedDisabler() { restore_(); }

   SpiScopedDisabler(SpiScopedDisabler const&) = delete;
   auto operator=(SpiScopedDisabler const&) -> SpiScopedDisabler& = delete;
   SpiScopedDisabler(SpiScopedDisabler&&) = delete;
   auto operator=(SpiScopedDisabler&&) -> SpiScopedDisabler& = delete;

 private:
   auto disable_() noexcept -> void
   {
      saved_state_ = register_->cr1 & SPI_SSPCR1_SSE_BITS;
      clear_register_bits(register_->cr1, SPI_SSPCR1_SSE_BITS);
   }

   auto restore_() noexcept -> void { set_register_bits(register_->cr1, saved_state_); }

   spi_hw_t* register_{nullptr};
   std::uint32_t saved_state_{0};
};

// -----------------------------------------------------------------------------
// SpiController
// -----------------------------------------------------------------------------

//
// init
//

auto SpiController::init(SpiConfig const& config) -> void
{
   assert_reset();
   deassert_reset();
   configure(config);
   enable_dma();
   // enable();
}

//
// configure
//

auto SpiController::configure(SpiConfig const& config) -> void
{
   auto scoped_disabler = SpiScopedDisabler{&spi_hw_.get()};

   set_baudrate_unsafe_(config.baudrate_hz);
   set_clock_unsafe_(config.cpol, config.cpha);
   set_data_bits_unsafe_(config.data_bits);
}

//
// clear
//

auto SpiController::clear() noexcept -> void
{
   disable();
   disable_dma();
   assert_reset();
}

//
// set_data_bits
//

auto SpiController::set_data_bits_unsafe_(std::uint8_t num_bits) noexcept -> void
{
   assert(num_bits >= 4 && num_bits <= 16);
   write_register_masked(spi_hw_.get().cr0, num_bits - 1, SPI_SSPCR0_DSS_BITS);
}

auto SpiController::set_data_bits(std::uint8_t num_bits) noexcept -> void
{
   auto scoped_disabler = SpiScopedDisabler{&spi_hw_.get()};
   set_data_bits_unsafe_(num_bits);
}

//
// set_clock
//

auto SpiController::set_clock_unsafe_(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void
{
   auto cpol_val = std::to_underlying(cpol) << SPI_SSPCR0_SPO_LSB;
   auto cpha_val = std::to_underlying(cpha) << SPI_SSPCR0_SPH_LSB;
   write_register_masked(
      spi_hw_.get().cr0, cpol_val | cpha_val, SPI_SSPCR0_SPO_BITS | SPI_SSPCR0_SPH_BITS);
}

auto SpiController::set_clock(SpiClockPolarity cpol, SpiClockPhase cpha) noexcept -> void
{
   auto scoped_disabler = SpiScopedDisabler{&spi_hw_.get()};
   set_clock_unsafe_(cpol, cpha);
}

//
// spi_set_baudrate
//

auto SpiController::set_baudrate_unsafe_(std::uint32_t baudrate) noexcept -> std::uint32_t
{
   auto clock_freq = clock_get_hz(clk_peri);
   auto [prescale, scr] = calc_baudrate_dividers_(baudrate, clock_freq);

   spi_hw_.get().cpsr = prescale;
   write_register_masked(spi_hw_.get().cr0, scr << SPI_SSPCR0_SCR_LSB, SPI_SSPCR0_SCR_BITS);

   // F_SSPCLKOUT = F_SSPCLK / (CPSDVSR × (1 + SCR))
   return clock_freq / (prescale * (1 + scr));
}

auto SpiController::set_baudrate(std::uint32_t baudrate) noexcept -> std::uint32_t
{
   auto scoped_disabler = SpiScopedDisabler{&spi_hw_.get()};
   return set_baudrate_unsafe_(baudrate);
}

//
// calc_baudrate_dividers
//

auto SpiController::calc_baudrate_dividers_(
   std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
   -> std::pair<std::uint32_t, std::uint32_t>
{
   // F_SSPCLKOUT = F_SSPCLK / (CPSDVSR × (1 + SCR))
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

//
// get_baudrate
//

auto SpiController::baudrate() noexcept -> std::uint32_t
{
   auto clock_freq = clock_get_hz(clk_peri);
   auto prescale = spi_hw_.get().cpsr;
   auto scr = (spi_hw_.get().cr1 & SPI_SSPCR0_SCR_BITS) >> SPI_SSPCR0_SCR_LSB;
   return clock_freq / (prescale * (1 + scr));
}
} // namespace picocpp
