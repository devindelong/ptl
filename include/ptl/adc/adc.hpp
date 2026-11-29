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
#include "ptl/adc/basic_adc.hpp"
#include "ptl/clocks.hpp"
#include "ptl/gpio/gpio.hpp"
#include "ptl/gpio/gpio_pad.hpp"
#include "ptl/register/address.hpp"
#include "ptl/resets/resets.hpp"
#include "ptl/system.hpp"

#include <hardware/regs/intctrl.h>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <expected>

namespace ptl
{

// ----------------------------------------------------------------------
// ADC sample rate bounds (clk_adc = 48 MHz, the SDK default)
// ----------------------------------------------------------------------
//
// One conversion takes 96 cycles. Free-running conversions start every
// 1 + INT + FRAC / 256 cycles, with INT 16 bits and FRAC 8 bits.
//
// Max rate: 48 MHz / 96                    = 500,000 Hz
// Min rate: 48 MHz / (1 + 65535 + 255/256) =     732 Hz
// ----------------------------------------------------------------------

/**
 * @brief Checks if a GPIO is connected to an ADC input.
 *
 * GPIOs 26-29 on RP2040 and RP2350A, and 40-47 on RP2350B.
 *
 * @tparam Pin The GPIO number.
 */
template <std::size_t Pin>
concept valid_adc_gpio =
   Pin >= system::adc_base_pin && Pin < system::adc_base_pin + system::num_adc_channels - 1;

/**
 * @brief The ADC.
 *
 * Adds the parts that need other blocks (RESETS, clk_adc for the sample rate and the GPIO pads)
 * to the register-level interface in BasicAdc. There is only one ADC, so this is not a template.
 *
 * @code
 * using Adc = ptl::Adc;
 *
 * Adc::init();
 * Adc::init_input<26>();
 *
 * if (auto sample = Adc::read(Adc::input_of<26>))
 * {
 *    auto volts = Adc::to_volts(*sample);
 * }
 * @endcode
 */
class Adc : public BasicAdc<AdcHardwareAddress_v<0>>
{
   // The register-level ADC interface this builds on.
   using Base = BasicAdc<AdcHardwareAddress_v<0>>;
   using Reset = Resets<ResetBlock::adc>;

   // The INT and FRAC fields of DIV together, in 1/256ths of a cycle.
   static constexpr auto DIVIDER_MAX = std::uint32_t{ADC_DIV_INT_BITS | ADC_DIV_FRAC_BITS};
   static constexpr auto DIVIDER_ONE = std::uint32_t{256};

public:
   /// The ADC's interrupt line, for ptl::Irq. The FIFO interrupt raises it.
   static constexpr auto irq = static_cast<std::uint32_t>(ADC_IRQ_FIFO);

   /// The ADC reference voltage on most boards, in volts.
   static constexpr auto default_reference_volts = 3.3f;

   /**
    * @brief The ADC input connected to a GPIO.
    * @tparam Pin The GPIO number.
    */
   template <std::size_t Pin>
      requires valid_adc_gpio<Pin>
   static constexpr auto input_of = static_cast<std::uint8_t>(Pin - system::adc_base_pin);

   /**
    * @brief Resets the ADC, powers it up and waits until it is ready.
    *
    * After this, the ADC converts input 0 on start_once(), with round robin, the FIFO and the
    * temperature sensor off, and back-to-back free-running conversions.
    */
   static auto init() noexcept -> void
   {
      Reset::restart();
      Base::enable();
      Base::wait_ready();
   }

   /**
    * @brief Powers down the ADC and holds it in reset.
    */
   static auto deinit() noexcept -> void
   {
      Base::disable();
      Reset::hold();
   }

   /**
    * @brief Sets up a GPIO as an analog input.
    *
    * Disconnects the pin from every peripheral, turns off its pulls, and turns off its digital
    * input buffer (IE low) and output driver (OD high), so nothing but the ADC loads the pin.
    * The datasheet (RP2350 section 12.4.1) asks for both IE low and OD high; the SDK's
    * adc_gpio_init() leaves OD low.
    *
    * @tparam Pin The GPIO number.
    */
   template <std::size_t Pin>
      requires valid_adc_gpio<Pin>
   static auto init_input() noexcept -> void
   {
      // set_function() also removes pad isolation, which the analog path needs on RP2350, but it
      // clears OD, so the pad settings come after it.
      Gpio<Pin>::set_function(GpioFunction::none);
      GpioPad<Pin>::set_pull(GpioPull::none);
      GpioPad<Pin>::disable_input();
      GpioPad<Pin>::disable_output();
   }

   /**
    * @brief Sets the free-running sample rate to the closest one the divider can produce.
    *
    * Applies to start_many(), with every input in a round robin taking one sample of its own.
    *
    * @param rate_hz The requested rate, between clk_adc / 65537 and clk_adc / 96.
    * @return The actual sample rate.
    */
   static auto set_sample_rate(std::uint32_t rate_hz) noexcept -> std::uint32_t
   {
      const auto clock_freq = clock_frequency_();
      Base::set_clock_divider(calc_divider_(rate_hz, clock_freq));
      return calc_sample_rate_(clock_freq, Base::clock_divider());
   }

   /**
    * @brief Gets the free-running sample rate.
    * @return The sample rate.
    */
   [[nodiscard]] static auto sample_rate() noexcept -> std::uint32_t
   {
      return calc_sample_rate_(clock_frequency_(), Base::clock_divider());
   }

   /**
    * @brief Converts a 12-bit sample to volts.
    * @param sample The sample.
    * @param reference_volts The ADC reference voltage (ADC_AVDD).
    * @return The voltage.
    */
   [[nodiscard]] static constexpr auto
   to_volts(std::uint16_t sample, float reference_volts = default_reference_volts) noexcept
      -> float
   {
      return static_cast<float>(sample) * reference_volts / static_cast<float>(max_value + 1);
   }

   /**
    * @brief Converts a temperature sensor sample to degrees Celsius.
    *
    * Uses the datasheet's typical sensor: 0.706 V at 27 °C, falling 1.721 mV per °C. The result
    * varies by a few degrees from chip to chip, and with the reference voltage.
    *
    * @param sample The sample from temperature_input.
    * @param reference_volts The ADC reference voltage (ADC_AVDD).
    * @return The temperature in °C.
    */
   [[nodiscard]] static constexpr auto
   to_celsius(std::uint16_t sample, float reference_volts = default_reference_volts) noexcept
      -> float
   {
      static constexpr auto volts_at_27c = 0.706f;
      static constexpr auto volts_per_degree = 0.001721f;
      return 27.0f - (to_volts(sample, reference_volts) - volts_at_27c) / volts_per_degree;
   }

   /**
    * @brief Reads the on-chip temperature sensor once.
    *
    * Powers up the sensor if it is off. Selects temperature_input, so select an input again
    * before reading a GPIO. Do not use while free-running conversions are on.
    *
    * @param reference_volts The ADC reference voltage (ADC_AVDD).
    * @return The temperature in °C, or AdcError::conversion.
    */
   [[nodiscard]] static auto
   read_temperature(float reference_volts = default_reference_volts) noexcept
      -> Expected<float>
   {
      Base::enable_temperature_sensor();
      return Base::read(temperature_input)
         .transform([=](std::uint16_t sample) { return to_celsius(sample, reference_volts); });
   }

private:
   /**
    * @brief Gets the frequency of clk_adc, which clocks the ADC.
    *
    * The SDK runs clk_adc from the crystal and PLLs, so its frequency is always known. It is
    * unknown only if something switched it to the ROSC or a GPIN pin.
    */
   [[nodiscard]] static auto clock_frequency_() noexcept -> std::uint32_t
   {
      const auto hz = Clocks::frequency(ClockGenerator::adc);
      assert(hz.has_value());
      return hz.value_or(0);
   }

   /**
    * @brief The sample rate a divider gives: one conversion every max(96, 1 + divider / 256)
    * cycles.
    */
   [[nodiscard]] static constexpr auto
   calc_sample_rate_(std::uint32_t clock_freq, std::uint32_t divider) noexcept -> std::uint32_t
   {
      const auto period_256 =
         std::max<std::uint64_t>(DIVIDER_ONE + divider, cycles_per_conversion * DIVIDER_ONE);
      return static_cast<std::uint32_t>((std::uint64_t{clock_freq} * DIVIDER_ONE) / period_256);
   }

   /**
    * @brief Calculates the divider closest to the requested sample rate.
    *
    * Rates too fast for the ADC give back-to-back conversions, and rates too slow give the
    * slowest rate.
    */
   [[nodiscard]] static constexpr auto
   calc_divider_(std::uint32_t rate_hz, std::uint32_t clock_freq) noexcept -> std::uint32_t
   {
      assert(rate_hz > 0);
      assert(
         rate_hz >= clock_freq / (DIVIDER_MAX / DIVIDER_ONE + 2) &&
         rate_hz <= clock_freq / cycles_per_conversion);

      // The period in 1/256ths of a cycle, rounded to the nearest.
      const auto period_256 = (std::uint64_t{clock_freq} * DIVIDER_ONE + rate_hz / 2) / rate_hz;

      if (period_256 <= cycles_per_conversion * DIVIDER_ONE)
      {
         return 0; // back to back
      }
      return static_cast<std::uint32_t>(
         std::min<std::uint64_t>(period_256 - DIVIDER_ONE, DIVIDER_MAX));
   }
};

} // namespace ptl
