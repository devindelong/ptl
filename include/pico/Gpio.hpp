/**
 * @file Gpio.hpp
 * @brief This file adds a modern c++ interface to hardware gpio in pico-sdk.
 * @author Devin DeLong
 * @date 2025-01-11 (yyyy-mm-dd)
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#ifndef PICO_CPP_GPIO_HPP
#define PICO_CPP_GPIO_HPP

#include "hardware/platform_defs.h"
#include "hardware/gpio.h"

#include <bitset>
#include <cstdint>
#include <concepts>
#include <functional>
#include <utility>

namespace pico
{

#if PICO_RP2040
  enum class GpioFunction_RP2040
  {
    XIP  = GPIO_FUNC_XIP,
    SPI  = GPIO_FUNC_SPI,
    UART = GPIO_FUNC_UART,
    I2C  = GPIO_FUNC_I2C,
    PWM  = GPIO_FUNC_PWM,
    SIO  = GPIO_FUNC_SIO,
    PIO0 = GPIO_FUNC_PIO0,
    PIO1 = GPIO_FUNC_PIO1,
    GPCK = GPIO_FUNC_GPCK,
    USB  = GPIO_FUNC_USB,
    NONE = GPIO_FUNC_NULL
  };

  using GpioFunction = GpioFunction_RP2040;
#endif // PICO_RP2040


#if PICO_RP2350
  enum class GpioFunction_RP2350
  {
    HSTX            = GPIO_FUNC_HSTX,
    SPI             = GPIO_FUNC_SPI,
    UART            = GPIO_FUNC_UART,
    I2C             = GPIO_FUNC_I2C,
    PWM             = GPIO_FUNC_PWM,
    SIO             = GPIO_FUNC_SIO,
    PIO0            = GPIO_FUNC_PIO0,
    PIO1            = GPIO_FUNC_PIO1,
    PIO2            = GPIO_FUNC_PIO2,
    GPCK            = GPIO_FUNC_GPCK,
    XIP_CS1         = GPIO_FUNC_XIP_CS1,
    CORESIGHT_TRACE = GPIO_FUNC_CORESIGHT_TRACE,
    USB             = GPIO_FUNC_USB,
    UART_AUX        = GPIO_FUNC_UART_AUX,
    NONE            = GPIO_FUNC_NULL
  };

  using GpioFunction = GpioFunction_RP2350;
#endif // PICO_RP2350

  enum class GpioDirection : bool
  {
    In = false,
    OUT = true
  };

  enum class GpioSlewRate
  {
    SLOW = GPIO_SLEW_RATE_SLOW,
    FAST = GPIO_SLEW_RATE_FAST
  };

  enum class GpioDriveStrength
  {
    CURRENT_2MA  = GPIO_DRIVE_STRENGTH_2MA,
    CURRENT_4MA  = GPIO_DRIVE_STRENGTH_4MA,
    CURRENT_8MA  = GPIO_DRIVE_STRENGTH_8MA,
    CURRENT_12MA = GPIO_DRIVE_STRENGTH_12MA,
  };

  enum class GpioOutput : bool
  {
    LOW = false,
    HIGH = true
  };

  enum class GpioOverride : std::uint32_t
  {
    NORMAL = GPIO_OVERRIDE_NORMAL,
    INVERT = GPIO_OVERRIDE_INVERT,
    LOW    = GPIO_OVERRIDE_LOW,
    HIGH   = GPIO_OVERRIDE_HIGH
};


  enum class GpioIrqLevel : std::uint32_t
  {
    LOW     = GPIO_IRQ_LEVEL_LOW,
    HIGH    = GPIO_IRQ_LEVEL_HIGH,
    FALLING = GPIO_IRQ_EDGE_FALL,
    RISING  = GPIO_IRQ_EDGE_RISE
  };

  [[nodiscard]] constexpr GpioIrqLevel operator~(GpioIrqLevel val) noexcept
  {
    return static_cast<GpioIrqLevel>(~std::to_underlying(val));
  }

  [[nodiscard]] constexpr GpioIrqLevel operator|(GpioIrqLevel lhs,
                                                 GpioIrqLevel rhs) noexcept
  {
    return static_cast<GpioIrqLevel>(
      std::to_underlying(lhs) | std::to_underlying(rhs)
      );
  }

  constexpr void operator|=(GpioIrqLevel& lhs,
                            GpioIrqLevel rhs) noexcept
  {
    lhs = lhs | rhs;
  }

  [[nodiscard]] constexpr GpioIrqLevel operator&(GpioIrqLevel lhs,
                                                 GpioIrqLevel rhs) noexcept
  {
    return static_cast<GpioIrqLevel>(
      std::to_underlying(lhs) & std::to_underlying(rhs)
      );
  }

  constexpr void operator&=(GpioIrqLevel& lhs,
                            GpioIrqLevel rhs) noexcept
  {
    lhs = lhs & rhs;
  }

  [[nodiscard]] constexpr GpioIrqLevel operator^(GpioIrqLevel lhs,
                                                 GpioIrqLevel rhs) noexcept
  {
    return static_cast<GpioIrqLevel>(
      std::to_underlying(lhs) ^ std::to_underlying(rhs));
  }

  constexpr void operator^=(GpioIrqLevel& lhs,
                            GpioIrqLevel rhs) noexcept
  {
    lhs = lhs ^ rhs;
  }



class Gpio
{
public:
  using Direction     = GpioDirection;
  using Output        = GpioOutput;
  using Function      = GpioFunction;
  using IrqLevel      = GpioIrqLevel;
  using SlewRate      = GpioSlewRate;
  using DriveStrength = GpioDriveStrength;
  using Override      = GpioOverride;

  using CallbackType = std::function<void(std::size_t, IrqLevel)>;


  explicit constexpr Gpio(std::size_t num) : _num{num}
  {
    assert(num <= NUM_BANK0_GPIOS);
  }

  constexpr auto num() const noexcept { return _num; }


  /**
   * @brief Get raw value of all GPIOs.
   */
  static auto get_all() noexcept -> std::bitset<NUM_BANK0_GPIOS>
  {
    return std::bitset<NUM_BANK0_GPIOS>{gpio_get_all64()};
  }

  //
  // Init
  //

  /**
   * @brief Initialise a GPIO for (enabled I/O and set func to GPIO_FUNC_SIO)
   */
  auto init() noexcept -> void
  {
    gpio_init(_num);
  }

  /**
   * @brief Resets a GPIO back to the NULL function, i.e. disables it.
   */
  auto deinit() noexcept -> void
  {
    gpio_deinit(_num);
  }

  /**
   * @brief Initialise multiple GPIOs (enabled I/O and set func to GPIO_FUNC_SIO)
   */
  template <std::size_t N>
  static auto init(std::bitset<N> select) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_init_mask(static_cast<std::uint64_t>(select.to_ulong()));
  }

  //
  // GPIO Function
  //

  /**
   * @brief Sets the GPIO function
   */
  auto set_function(Function fn) noexcept -> void
  {
    gpio_set_function(_num, static_cast<gpio_function_t>(fn));
  }

  /**
   * @brief Gets the current GPIO function
   */
  [[nodiscard]] auto get_function(Function fn) const noexcept -> Function
  {
    return static_cast<Function>(gpio_get_function(_num));
  }

  /**
   * @brief Select the function for multiple GPIOs.
   */
  template <std::size_t N>
  static auto set_function(std::bitset<N> select, Function fn) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_set_function_masked64(
      static_cast<std::uint64_t>(select.to_ulong()),
      static_cast<gpio_function_t>(fn)
      );
  }

  //
  // Output
  //

  /**
   * @brief Drive high every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto set_output_high(std::bitset<N> select) noexcept -> void
  {
    gpio_set_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Drive low every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto set_output_low(std::bitset<N> select) noexcept -> void
  {
    gpio_clr_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Toggle every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto toggle(std::bitset<N> select) noexcept -> void
  {
    gpio_xor_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Toggles the GPIO pin.
   */
  auto toggle() noexcept -> Output
  {
    auto out = (get_output() == Output::HIGH) ? Output::LOW : Output::HIGH;
    set_output(out);
    return out;
  }

  /**
   * @brief Drive a single GPIO high/low.
   */
  auto set_output(Output value) noexcept -> void
  {
    gpio_put(_num, std::to_underlying(value));
  }

  auto set_output_high() noexcept -> void
  {
    set_output(Output::HIGH);
  }

  auto set_output_low() noexcept -> void
  {
    set_output(Output::LOW);
  }

  /**
   * @brief Determine whether a GPIO is currently driven high or low.
   */
  [[nodiscard]] auto get_output() const noexcept -> Output
  {
    return static_cast<Output>(gpio_get_out_level(_num));
  }

  /**
   * @brief Drive all pins simultaneously.
   */
  template <std::size_t N>
  static auto set_output(std::bitset<N> high_low) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_put_all64(static_cast<std::uint64_t>(high_low.to_ulong()));
  }

  /**
   * @brief Drive GPIOs high/low depending on parameters.
   */
  template <std::size_t N>
  static auto set_output(std::bitset<N> select, std::bitset<N> high_low) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_put_masked64(
      static_cast<std::uint64_t>(select.to_ulong()),
      static_cast<std::uint64_t>(high_low.to_ulong())
      );
  }

  //
  // Pull-up and pull-down control
  //

  /**
   * @brief Select up and down pulls on specific GPIO.
   */
  auto set_pulls(bool up, bool down) noexcept -> void
  {
    gpio_set_pulls(_num, up, down);
  }

  /**
   * @brief Set specified GPIO to be pulled up.
   */
  auto pull_up() noexcept -> void
  {
    gpio_pull_up(_num);
  }

  /**
   * @brief Determine if the specified GPIO is pulled up.
   */
  [[nodiscard]] auto is_pulled_up() const noexcept -> bool
  {
    return gpio_is_pulled_up(_num);
  }

  /**
   * @brief Set specified GPIO to be pulled down.
   */
  auto pull_down() noexcept -> void
  {
    gpio_pull_down(_num);
  }

  /**
   * @brief Determine if the specified GPIO is pulled down.
   */
  [[nodiscard]] auto is_pulled_down() const noexcept -> bool
  {
    return gpio_is_pulled_down(_num);
  }

  /**
   * @brief Disable pulls on specified GPIO.
   */
  auto disable_pulls() noexcept -> void
  {
    gpio_disable_pulls(_num);
  }

  //
  // GPIO direction
  //

  /**
   * @brief Set a single GPIO direction.
   */
  auto set_direction(Direction dir) noexcept -> void
  {
    gpio_set_dir(_num, std::to_underlying(dir));
  }

  /**
   * @brief Check if a specific GPIO direction is OUT.
   */
  [[nodiscard]] auto is_direction(Direction dir) const noexcept -> bool
  {
    return get_direction() == dir;
  }

  /**
   * @brief Get a specific GPIO direction.
   */
  [[nodiscard]] auto get_direction() const noexcept -> Direction
  {
    return static_cast<Direction>(gpio_get_dir(_num));
  }

  /**
   * @brief Set direction of all pins simultaneously.
   */
  template <std::size_t N>
  static auto set_direction(std::bitset<N> select) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_set_dir_all_bits64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Set multiple GPIO directions.
   */
  template <std::size_t N>
  static auto set_direction(std::bitset<N> select, std::bitset<N> dir) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_set_dir_masked64(
      static_cast<std::uint64_t>(select.to_ulong()),
      static_cast<std::uint64_t>(dir.to_ulong())
      );
  }

  /**
   * @brief Set a number of GPIOs to input.
   */
  template <std::size_t N>
  static auto set_direction_in(std::bitset<N> select) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_set_dir_in_masked64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Set a number of GPIOs to output.
   */
  template <std::size_t N>
  static auto set_direction_out(std::bitset<N> select) noexcept -> void
    requires (N <= NUM_BANK0_GPIOS)
  {
    gpio_set_dir_out_masked64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  //
  // Input enable/disable
  //

  /**
   * @brief Enable GPIO input.
   */
  auto set_input_enabled(bool enabled) noexcept -> void
  {
    gpio_set_input_enabled(_num, enabled);
  }

  /**
   * @brief Enable/disable GPIO input hysteresis (Schmitt trigger).
   */
  auto set_input_hysteresis_enabled(bool enabled) noexcept -> void
  {
    gpio_set_input_hysteresis_enabled(_num, enabled);
  }

  /**
   * @brief Determine whether input hysteresis is enabled on a specified GPIO.
   */
  [[nodiscard]] auto is_input_hysteresis_enabled() const noexcept -> bool
  {
    return gpio_is_input_hysteresis_enabled(_num);
  }

  //
  // Override
  //

  /**
   * @brief Set GPIO IRQ override.
   */
  auto set_irq_override(Override value) noexcept -> void
  {
    gpio_set_irqover(_num, std::to_underlying(value));
  }

  /**
   * @brief Set GPIO output override.
   */
  auto set_output_override(Override value) noexcept -> void
  {
    gpio_set_outover(_num, std::to_underlying(value));
  }

  /**
   * @brief Set GPIO output override.
   */
  auto set_input_override(Override value) noexcept -> void
  {
    gpio_set_inover(_num, std::to_underlying(value));
  }

  /**
   * @brief Select GPIO output enable override.
   */
  auto set_output_enable_override(Override value) noexcept -> void
  {
    gpio_set_oeover(_num, std::to_underlying(value));
  }

  //
  // Slew rate.
  //

  /**
   * @brief Sets the slew rate.
   */
  auto set_slew_rate(SlewRate rate) noexcept -> void
  {
    gpio_set_slew_rate(_num, static_cast<gpio_slew_rate>(rate));
  }

  /**
   * @brief Gets the slew rate.
   */
  [[nodiscard]] auto get_slew_rate() const noexcept -> SlewRate
  {
    return static_cast<SlewRate>(gpio_get_slew_rate(_num));
  }

  //
  // Drive strength
  //

  /**
   * @brief Sets the drive strength.
   */
  auto set_drive_strength(DriveStrength strength) noexcept -> void
  {
    gpio_set_drive_strength(_num, static_cast<gpio_drive_strength>(strength));
  }

  /**
   * @brief Gets the current drive strength.
   */
  [[nodiscard]] auto get_drive_strength() const noexcept -> DriveStrength
  {
    return static_cast<DriveStrength>(gpio_get_drive_strength(_num));
  }

  //
  // Callbacks
  //

  template <std::same_as<CallbackType> Func>
  auto set_callback(Func&& func) noexcept -> void
  {
    _callbacks[_num] = std::forward<Func>(func);
  }

private:

   std::size_t _num{0};

  //! Holds an IRQ callback.
  static inline CallbackType _callbacks[NUM_BANK0_GPIOS]{nullptr};

};

} //namespace pico

#endif // PICO_CPP_GPIO_HPP
