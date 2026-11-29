/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/adc/adc_enums.hpp"
#include "ptl/register/atomic.hpp"
#include "ptl/system.hpp"

#include <hardware/structs/adc.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <utility>

namespace ptl
{

/**
 * @brief Register-level interface to the ADC block.
 *
 * All members are static. This touches only the ADC registers. Anything that needs another
 * block, such as RESETS, clk_adc for the sample rate or the GPIO pads, belongs in a derived class
 * such as Adc.
 *
 * Inputs are numbered from 0. Inputs 0 to num_inputs - 2 are GPIOs, starting at
 * system::adc_base_pin, and the last input is the temperature sensor.
 *
 * @tparam Address The base address of the ADC register block.
 */
template <std::uintptr_t Address>
class BasicAdc
{
public:
   /// The number of ADC inputs, including the temperature sensor.
   static constexpr auto num_inputs = system::num_adc_channels;

   /// The input connected to the on-chip temperature sensor.
   static constexpr auto temperature_input = static_cast<std::uint8_t>(num_inputs - 1);

   /// The number of bits in a sample, and the largest sample value.
   static constexpr auto resolution_bits = std::uint8_t{12};
   static constexpr auto max_value = std::uint16_t{(1u << resolution_bits) - 1};

   /// The number of samples the FIFO holds: 4 on RP2040, 8 on RP2350.
#if PICO_RP2040
   static constexpr auto fifo_depth = std::size_t{4};
#else
   static constexpr auto fifo_depth = std::size_t{8};
#endif

   /// The number of clk_adc cycles one conversion takes.
   static constexpr auto cycles_per_conversion = std::uint32_t{96};

   /**
    * @brief A type that holds a value on success or an AdcError on failure.
    */
   template <typename T>
   using Expected = std::expected<T, AdcError>;

   /**
    * @brief Gets a reference to the HW register struct.
    * @return The ADC register struct.
    */
   [[nodiscard]] static auto hw() noexcept -> adc_hw_t&
   {
      return *reinterpret_cast<adc_hw_t*>(Address);
   }

   /**
    * @brief Gets the base address of the ADC register block.
    * @return The base address.
    */
   [[nodiscard]] static consteval auto hardware_address() noexcept -> std::uint32_t
   {
      return Address;
   }

   // ------------------------------------------------------------------------------------
   // Enable
   // ------------------------------------------------------------------------------------

   /**
    * @brief Powers up the ADC. Wait for ready() before starting a conversion.
    */
   static auto enable() noexcept -> void { atomic_register_set(hw().cs, ADC_CS_EN_BITS); }

   /**
    * @brief Powers down the ADC. Stops free-running conversions first.
    */
   static auto disable() noexcept -> void
   {
      stop_many();
      atomic_register_clear(hw().cs, ADC_CS_EN_BITS);
   }

   /**
    * @brief Checks if the ADC is powered up.
    * @return True if the EN bit is set.
    */
   [[nodiscard]] static auto enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_EN_BITS);
   }

   /**
    * @brief Checks if the ADC is ready to start a conversion.
    *
    * False while a conversion is in progress, and for a short time after enable().
    *
    * @return True if the READY bit is set.
    */
   [[nodiscard]] static auto ready() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_READY_BITS);
   }

   /**
    * @brief Waits until the ADC is ready to start a conversion.
    */
   static auto wait_ready() noexcept -> void
   {
      while (not ready())
      {
      }
   }

   /**
    * @brief Powers up the temperature sensor. Off at reset.
    */
   static auto enable_temperature_sensor() noexcept -> void
   {
      atomic_register_set(hw().cs, ADC_CS_TS_EN_BITS);
   }

   /**
    * @brief Powers down the temperature sensor.
    */
   static auto disable_temperature_sensor() noexcept -> void
   {
      atomic_register_clear(hw().cs, ADC_CS_TS_EN_BITS);
   }

   /**
    * @brief Checks whether the temperature sensor is powered up.
    * @return True if the TS_EN bit is set.
    */
   [[nodiscard]] static auto temperature_sensor_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_TS_EN_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Input selection
   // ------------------------------------------------------------------------------------

   /**
    * @brief Selects the input for the next conversion.
    *
    * With round robin on, this is the input the rotation starts from.
    *
    * @param input The input, in the range [0, num_inputs).
    */
   static auto select_input(std::uint8_t input) noexcept -> void
   {
      assert(input < num_inputs);
      write_register_masked(
         hw().cs, static_cast<std::uint32_t>(input) << ADC_CS_AINSEL_LSB, ADC_CS_AINSEL_BITS);
   }

   /**
    * @brief Gets the selected input.
    *
    * With round robin on, this moves to the next input after each conversion.
    *
    * @return The input, in the range [0, num_inputs).
    */
   [[nodiscard]] static auto input() noexcept -> std::uint8_t
   {
      return static_cast<std::uint8_t>((hw().cs & ADC_CS_AINSEL_BITS) >> ADC_CS_AINSEL_LSB);
   }

   /**
    * @brief Sets the inputs to rotate through, one per conversion.
    *
    * Bit n of the mask selects input n. After each conversion the ADC moves to the next input in
    * the mask. A mask of 0 turns round robin off, which is the reset state.
    *
    * @param mask The inputs to rotate through.
    */
   static auto set_round_robin(std::uint32_t mask) noexcept -> void
   {
      assert(mask < (1u << num_inputs));
      write_register_masked(hw().cs, mask << ADC_CS_RROBIN_LSB, ADC_CS_RROBIN_BITS);
   }

   /**
    * @brief Gets the inputs being rotated through.
    * @return The round robin mask; 0 if round robin is off.
    */
   [[nodiscard]] static auto round_robin() noexcept -> std::uint32_t
   {
      return (hw().cs & ADC_CS_RROBIN_BITS) >> ADC_CS_RROBIN_LSB;
   }

   // ------------------------------------------------------------------------------------
   // Conversions
   // ------------------------------------------------------------------------------------

   /**
    * @brief Starts one conversion of the selected input.
    *
    * The result is in result() once ready() is true, and is also pushed to the FIFO if it is on.
    */
   static auto start_once() noexcept -> void
   {
      atomic_register_set(hw().cs, ADC_CS_START_ONCE_BITS);
   }

   /**
    * @brief Starts converting continuously, at the rate set by the clock divider.
    *
    * Results go to the FIFO, so turn it on with set_fifo() first.
    */
   static auto start_many() noexcept -> void
   {
      atomic_register_set(hw().cs, ADC_CS_START_MANY_BITS);
   }

   /**
    * @brief Stops converting continuously. The conversion in progress finishes.
    */
   static auto stop_many() noexcept -> void
   {
      atomic_register_clear(hw().cs, ADC_CS_START_MANY_BITS);
   }

   /**
    * @brief Checks whether the ADC is converting continuously.
    * @return True if the START_MANY bit is set.
    */
   [[nodiscard]] static auto running() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_START_MANY_BITS);
   }

   /**
    * @brief Gets the result of the most recent conversion, without checking for errors.
    * @return The 12-bit sample.
    */
   [[nodiscard]] static auto result() noexcept -> std::uint16_t
   {
      return static_cast<std::uint16_t>(hw().result & ADC_RESULT_BITS);
   }

   /**
    * @brief Checks whether the most recent conversion had an error.
    * @return True if the ERR bit is set.
    */
   [[nodiscard]] static auto conversion_error() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_ERR_BITS);
   }

   /**
    * @brief Checks whether any conversion has had an error since clear_error_history().
    * @return True if the ERR_STICKY bit is set.
    */
   [[nodiscard]] static auto error_history() noexcept -> bool
   {
      return static_cast<bool>(hw().cs & ADC_CS_ERR_STICKY_BITS);
   }

   /**
    * @brief Clears the error history flag.
    */
   static auto clear_error_history() noexcept -> void
   {
      // ERR_STICKY is cleared by writing 1.
      atomic_register_set(hw().cs, ADC_CS_ERR_STICKY_BITS);
   }

   /**
    * @brief Converts the selected input once and waits for the result.
    *
    * Do not use while free-running conversions are on.
    *
    * @return The 12-bit sample, or AdcError::conversion.
    */
   [[nodiscard]] static auto read() noexcept -> Expected<std::uint16_t>
   {
      wait_ready();
      start_once();
      wait_ready();

      if (conversion_error())
      {
         return std::unexpected{AdcError::conversion};
      }
      return result();
   }

   /**
    * @brief Selects an input, converts it once and waits for the result.
    * @param input The input, in the range [0, num_inputs).
    * @return The 12-bit sample, or AdcError::conversion.
    */
   [[nodiscard]] static auto read(std::uint8_t input) noexcept
      -> Expected<std::uint16_t>
   {
      select_input(input);
      return read();
   }

   // ------------------------------------------------------------------------------------
   // Clock divider
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the free-running sample period, in 1/256ths of a clk_adc cycle.
    *
    * One conversion starts every 1 + divider / 256 cycles. A period shorter than
    * cycles_per_conversion converts back to back instead. Has no effect on start_once().
    *
    * @param divider The INT and FRAC fields together: INT in bits 8-23, FRAC in bits 0-7.
    */
   static auto set_clock_divider(std::uint32_t divider) noexcept -> void
   {
      assert(divider <= (ADC_DIV_INT_BITS | ADC_DIV_FRAC_BITS));
      hw().div = divider;
   }

   /**
    * @brief Gets the free-running sample period, in 1/256ths of a clk_adc cycle.
    * @return The INT and FRAC fields together; 0 at reset, which is back-to-back conversions.
    */
   [[nodiscard]] static auto clock_divider() noexcept -> std::uint32_t
   {
      return hw().div & (ADC_DIV_INT_BITS | ADC_DIV_FRAC_BITS);
   }

   // ------------------------------------------------------------------------------------
   // FIFO
   // ------------------------------------------------------------------------------------

   /**
    * @brief Turns on the FIFO, so every conversion result is pushed to it.
    *
    * Each entry records whether its conversion had an error, which try_read_fifo() reports.
    *
    * @param config The threshold, DMA request and byte shift settings.
    */
   static auto set_fifo(AdcFifoConfig const& config) noexcept -> void
   {
      assert(config.threshold >= 1 && config.threshold <= fifo_depth);

      auto value = std::uint32_t{ADC_FCS_EN_BITS | ADC_FCS_ERR_BITS};
      value |= static_cast<std::uint32_t>(config.threshold) << ADC_FCS_THRESH_LSB;
      if (config.dma)
      {
         value |= ADC_FCS_DREQ_EN_BITS;
      }
      if (config.shift_to_byte)
      {
         value |= ADC_FCS_SHIFT_BITS;
      }

      constexpr auto mask = ADC_FCS_EN_BITS | ADC_FCS_ERR_BITS | ADC_FCS_THRESH_BITS |
                            ADC_FCS_DREQ_EN_BITS | ADC_FCS_SHIFT_BITS;
      write_register_masked(hw().fcs, value, mask);
   }

   /**
    * @brief Turns off the FIFO and its DMA request. Samples already in it stay there.
    */
   static auto disable_fifo() noexcept -> void
   {
      atomic_register_clear(hw().fcs, ADC_FCS_EN_BITS | ADC_FCS_DREQ_EN_BITS);
   }

   /**
    * @brief Checks whether the FIFO is on.
    * @return True if the FCS EN bit is set.
    */
   [[nodiscard]] static auto fifo_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().fcs & ADC_FCS_EN_BITS);
   }

   /**
    * @brief Gets the number of samples in the FIFO.
    * @return The number of samples, in the range [0, fifo_depth].
    */
   [[nodiscard]] static auto fifo_level() noexcept -> std::size_t
   {
      return (hw().fcs & ADC_FCS_LEVEL_BITS) >> ADC_FCS_LEVEL_LSB;
   }

   /**
    * @brief Checks if the FIFO is empty.
    * @return True if empty.
    */
   [[nodiscard]] static auto fifo_empty() noexcept -> bool
   {
      return static_cast<bool>(hw().fcs & ADC_FCS_EMPTY_BITS);
   }

   /**
    * @brief Checks if the FIFO is full.
    * @return True if full.
    */
   [[nodiscard]] static auto fifo_full() noexcept -> bool
   {
      return static_cast<bool>(hw().fcs & ADC_FCS_FULL_BITS);
   }

   /**
    * @brief Checks whether a sample was lost because the FIFO was full.
    * @return True if the OVER bit is set. Stays set until clear_fifo_flags().
    */
   [[nodiscard]] static auto fifo_overflowed() noexcept -> bool
   {
      return static_cast<bool>(hw().fcs & ADC_FCS_OVER_BITS);
   }

   /**
    * @brief Checks whether the FIFO was read while empty.
    * @return True if the UNDER bit is set. Stays set until clear_fifo_flags().
    */
   [[nodiscard]] static auto fifo_underflowed() noexcept -> bool
   {
      return static_cast<bool>(hw().fcs & ADC_FCS_UNDER_BITS);
   }

   /**
    * @brief Clears the overflow and underflow flags.
    */
   static auto clear_fifo_flags() noexcept -> void
   {
      // OVER and UNDER are cleared by writing 1.
      atomic_register_set(hw().fcs, ADC_FCS_OVER_BITS | ADC_FCS_UNDER_BITS);
   }

   /**
    * @brief Reads a sample from the FIFO if one is there.
    *
    * With AdcFifoConfig::shift_to_byte on, the sample is 8 bits.
    *
    * @return The sample, AdcError::fifo_empty if there was none, or AdcError::conversion.
    */
   [[nodiscard]] static auto try_read_fifo() noexcept -> Expected<std::uint16_t>
   {
      if (fifo_empty())
      {
         return std::unexpected{AdcError::fifo_empty};
      }
      return from_fifo_(hw().fifo);
   }

   /**
    * @brief Reads a sample from the FIFO, waiting until one arrives.
    *
    * Waits forever if no conversions are running; use try_read_fifo() to poll instead.
    *
    * @return The sample, or AdcError::conversion.
    */
   [[nodiscard]] static auto read_fifo() noexcept -> Expected<std::uint16_t>
   {
      while (fifo_empty())
      {
      }
      return from_fifo_(hw().fifo);
   }

   /**
    * @brief Discards every sample in the FIFO.
    */
   static auto clear_fifo() noexcept -> void
   {
      while (not fifo_empty())
      {
         std::ignore = hw().fifo;
      }
   }

   // ------------------------------------------------------------------------------------
   // Interrupt
   //
   // The ADC has one interrupt source: the FIFO holding at least its threshold of samples (see
   // set_fifo()). It raises the ADC's interrupt line, Adc::irq. Install a handler on that line
   // with ptl::Irq, then enable it here. It is a level that clears itself once the handler reads
   // the FIFO below the threshold, so there is nothing to clear.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Raises ADC_IRQ_FIFO while the FIFO is at or above its threshold.
    *
    * The interrupt clears itself once enough samples are read, so the handler must read the
    * FIFO down below the threshold.
    */
   static auto enable_fifo_interrupt() noexcept -> void
   {
      atomic_register_set(hw().inte, ADC_INTE_FIFO_BITS);
   }

   /**
    * @brief Stops raising ADC_IRQ_FIFO.
    */
   static auto disable_fifo_interrupt() noexcept -> void
   {
      atomic_register_clear(hw().inte, ADC_INTE_FIFO_BITS);
   }

   /**
    * @brief Checks whether the FIFO interrupt is enabled.
    * @return True if the INTE FIFO bit is set.
    */
   [[nodiscard]] static auto fifo_interrupt_enabled() noexcept -> bool
   {
      return static_cast<bool>(hw().inte & ADC_INTE_FIFO_BITS);
   }

   /**
    * @brief Checks whether the FIFO is at or above its threshold, whether or not the interrupt
    * is enabled.
    * @return True if the raw FIFO interrupt bit is set.
    */
   [[nodiscard]] static auto fifo_interrupt_pending() noexcept -> bool
   {
      return static_cast<bool>(hw().intr & ADC_INTR_FIFO_BITS);
   }

private:
   /**
    * @brief Splits a FIFO entry into the sample or its error.
    */
   [[nodiscard]] static constexpr auto from_fifo_(std::uint32_t entry) noexcept
      -> Expected<std::uint16_t>
   {
      if (entry & ADC_FIFO_ERR_BITS)
      {
         return std::unexpected{AdcError::conversion};
      }
      return static_cast<std::uint16_t>(entry & ADC_FIFO_VAL_BITS);
   }
};

} // namespace ptl
