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

#include "pico/system.hpp"

#include "hardware/gpio.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <concepts>
#include <functional>
#include <utility>

namespace pico
{

  template <std::size_t N>
  concept valid_gpio_number = N <= pico::system::num_bank0_gpios;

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
    Out = true
  };

  enum class GpioSlewRate
  {
    Slow = GPIO_SLEW_RATE_SLOW,
    Fast = GPIO_SLEW_RATE_FAST
  };

  enum class GpioDriveStrength
  {
    Current_2mA  = GPIO_DRIVE_STRENGTH_2MA,
    Current_4mA  = GPIO_DRIVE_STRENGTH_4MA,
    Current_8mA  = GPIO_DRIVE_STRENGTH_8MA,
    Current_12mA = GPIO_DRIVE_STRENGTH_12MA,
  };

  enum class GpioOutput : bool
  {
    Low = false,
    High = true
  };

  enum class GpioOverride : std::uint32_t
  {
    Normal = GPIO_OVERRIDE_NORMAL,
    Invert = GPIO_OVERRIDE_INVERT,
    Low    = GPIO_OVERRIDE_LOW,
    High   = GPIO_OVERRIDE_HIGH
};


  enum class GpioIrqLevel : std::uint32_t
  {
    Low     = GPIO_IRQ_LEVEL_LOW,
    High    = GPIO_IRQ_LEVEL_HIGH,
    Falling = GPIO_IRQ_EDGE_FALL,
    Rising  = GPIO_IRQ_EDGE_RISE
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

  using IrqHandler = std::function<void(std::size_t, GpioIrqLevel)>;

public:
  using Direction     = GpioDirection;
  using Output        = GpioOutput;
  using Function      = GpioFunction;
  using IrqLevel      = GpioIrqLevel;
  using SlewRate      = GpioSlewRate;
  using DriveStrength = GpioDriveStrength;
  using Override      = GpioOverride;

  using IrqCallback = std::function<void(Gpio, IrqLevel)>;
  using Bitset   = std::bitset<pico::system::num_bank0_gpios>;


  explicit constexpr Gpio(std::size_t num) : num_{num}
  {
    assert(num <= pico::system::num_bank0_gpios);
  }

  constexpr auto num() const noexcept
  {
    return num_;
  }

  constexpr static auto max_num() noexcept -> std::size_t
  {
    return system::num_bank0_gpios;
  }

  /**
   * @brief Get raw value of all GPIOs.
   */
  static auto get_all() noexcept -> Bitset
  {
    return Bitset{gpio_get_all64()};
  }

  // ---------------------------------------------------------------------------
  // Init
  // ---------------------------------------------------------------------------

  /**
   * @brief Initialise a GPIO for (enabled I/O and set func to GPIO_FUNC_SIO)
   */
  auto init() noexcept -> void
  {
    gpio_init(num_);
  }

  /**
   * @brief Resets a GPIO back to the NULL function, i.e. disables it.
   */
  auto deinit() noexcept -> void
  {
    gpio_deinit(num_);
  }

  /**
   * @brief Initialise multiple GPIOs (enabled I/O and set func to GPIO_FUNC_SIO)
   */
  template <std::size_t N>
  static auto init(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_init_mask(static_cast<std::uint64_t>(select.to_ulong()));
  }

  // ---------------------------------------------------------------------------
  // GPIO Function
  // ---------------------------------------------------------------------------

  /**
   * @brief Sets the GPIO function
   */
  auto set_function(Function fn) noexcept -> void
  {
    gpio_set_function(num_, static_cast<gpio_function_t>(fn));
  }

  /**
   * @brief Gets the current GPIO function
   */
  [[nodiscard]] auto get_function(Function fn) const noexcept -> Function
  {
    return static_cast<Function>(gpio_get_function(num_));
  }

  /**
   * @brief Select the function for multiple GPIOs.
   */
  template <std::size_t N>
  static auto set_function(std::bitset<N> select, Function fn) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_set_function_masked64(
      static_cast<std::uint64_t>(select.to_ulong()),
      static_cast<gpio_function_t>(fn)
      );
  }

  // ---------------------------------------------------------------------------
  // Output
  // ---------------------------------------------------------------------------

  /**
   * @brief Drive high every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto set_output_high(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_set_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Drive low every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto set_output_low(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_clr_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Toggle every GPIO appearing in mask.
   */
  template <std::size_t N>
  static auto toggle(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_xor_mask64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Toggles the GPIO pin.
   */
  auto toggle() noexcept -> Output
  {
    auto out = (get_output() == Output::High) ? Output::Low : Output::High;
    set_output(out);
    return out;
  }

  /**
   * @brief Drive a single GPIO high/low.
   */
  auto set_output(Output value) noexcept -> void
  {
    gpio_put(num_, std::to_underlying(value));
  }

  auto set_output_high() noexcept -> void
  {
    set_output(Output::High);
  }

  auto set_output_low() noexcept -> void
  {
    set_output(Output::Low);
  }

  /**
   * @brief Determine whether a GPIO is currently driven high or low.
   */
  [[nodiscard]] auto get_output() const noexcept -> Output
  {
    return static_cast<Output>(gpio_get_out_level(num_));
  }

  /**
   * @brief Drive all pins simultaneously.
   */
  template <std::size_t N>
  static auto set_output(std::bitset<N> high_low) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_put_all64(static_cast<std::uint64_t>(high_low.to_ulong()));
  }

  /**
   * @brief Drive GPIOs high/low depending on parameters.
   */
  template <std::size_t N>
  static auto set_output(std::bitset<N> select, std::bitset<N> high_low) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_put_masked64(
      static_cast<std::uint64_t>(select.to_ulong()),
      static_cast<std::uint64_t>(high_low.to_ulong())
      );
  }

  // ---------------------------------------------------------------------------
  // Pull-up and pull-down control
  // ---------------------------------------------------------------------------

  /**
   * @brief Select up and down pulls on specific GPIO.
   */
  auto set_pulls(bool up, bool down) noexcept -> void
  {
    gpio_set_pulls(num_, up, down);
  }

  /**
   * @brief Set specified GPIO to be pulled up.
   */
  auto pull_up() noexcept -> void
  {
    gpio_pull_up(num_);
  }

  /**
   * @brief Determine if the specified GPIO is pulled up.
   */
  [[nodiscard]] auto is_pulled_up() const noexcept -> bool
  {
    return gpio_is_pulled_up(num_);
  }

  /**
   * @brief Set specified GPIO to be pulled down.
   */
  auto pull_down() noexcept -> void
  {
    gpio_pull_down(num_);
  }

  /**
   * @brief Determine if the specified GPIO is pulled down.
   */
  [[nodiscard]] auto is_pulled_down() const noexcept -> bool
  {
    return gpio_is_pulled_down(num_);
  }

  /**
   * @brief Disable pulls on specified GPIO.
   */
  auto disable_pulls() noexcept -> void
  {
    gpio_disable_pulls(num_);
  }

  // ---------------------------------------------------------------------------
  // GPIO direction
  // ---------------------------------------------------------------------------

  /**
   * @brief Set a single GPIO direction.
   */
  auto set_direction(Direction dir) noexcept -> void
  {
    gpio_set_dir(num_, std::to_underlying(dir));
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
    return static_cast<Direction>(gpio_get_dir(num_));
  }

  /**
   * @brief Set direction of all pins simultaneously.
   */
  template <std::size_t N>
  static auto set_direction(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_set_dir_all_bits64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Set multiple GPIO directions.
   */
  template <std::size_t N>
  static auto set_direction(std::bitset<N> select, std::bitset<N> dir) noexcept -> void
    requires valid_gpio_number<N>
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
    requires valid_gpio_number<N>
  {
    gpio_set_dir_in_masked64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  /**
   * @brief Set a number of GPIOs to output.
   */
  template <std::size_t N>
  static auto set_direction_out(std::bitset<N> select) noexcept -> void
    requires valid_gpio_number<N>
  {
    gpio_set_dir_out_masked64(static_cast<std::uint64_t>(select.to_ulong()));
  }

  // ---------------------------------------------------------------------------
  // Input enable/disable
  // ---------------------------------------------------------------------------

  /**
   * @brief Enable GPIO input.
   */
  auto set_input_enabled(bool enabled) noexcept -> void
  {
    gpio_set_input_enabled(num_, enabled);
  }

  /**
   * @brief Enable/disable GPIO input hysteresis (Schmitt trigger).
   */
  auto set_input_hysteresis_enabled(bool enabled) noexcept -> void
  {
    gpio_set_input_hysteresis_enabled(num_, enabled);
  }

  /**
   * @brief Determine whether input hysteresis is enabled on a specified GPIO.
   */
  [[nodiscard]] auto is_input_hysteresis_enabled() const noexcept -> bool
  {
    return gpio_is_input_hysteresis_enabled(num_);
  }

  // ---------------------------------------------------------------------------
  // Override
  // ---------------------------------------------------------------------------

  /**
   * @brief Set GPIO IRQ override.
   */
  auto set_irq_override(Override value) noexcept -> void
  {
    gpio_set_irqover(num_, std::to_underlying(value));
  }

  /**
   * @brief Set GPIO output override.
   */
  auto set_output_override(Override value) noexcept -> void
  {
    gpio_set_outover(num_, std::to_underlying(value));
  }

  /**
   * @brief Set GPIO output override.
   */
  auto set_input_override(Override value) noexcept -> void
  {
    gpio_set_inover(num_, std::to_underlying(value));
  }

  /**
   * @brief Select GPIO output enable override.
   */
  auto set_output_enable_override(Override value) noexcept -> void
  {
    gpio_set_oeover(num_, std::to_underlying(value));
  }

  // ---------------------------------------------------------------------------
  // Slew rate.
  // ---------------------------------------------------------------------------

  /**
   * @brief Sets the slew rate.
   */
  auto set_slew_rate(SlewRate rate) noexcept -> void
  {
    gpio_set_slew_rate(num_, static_cast<gpio_slew_rate>(rate));
  }

  /**
   * @brief Gets the slew rate.
   */
  [[nodiscard]] auto get_slew_rate() const noexcept -> SlewRate
  {
    return static_cast<SlewRate>(gpio_get_slew_rate(num_));
  }

  // ---------------------------------------------------------------------------
  // Drive strength
  // ---------------------------------------------------------------------------

  /**
   * @brief Sets the drive strength.
   */
  auto set_drive_strength(DriveStrength strength) noexcept -> void
  {
    gpio_set_drive_strength(num_, static_cast<gpio_drive_strength>(strength));
  }

  /**
   * @brief Gets the current drive strength.
   */
  [[nodiscard]] auto get_drive_strength() const noexcept -> DriveStrength
  {
    return static_cast<DriveStrength>(gpio_get_drive_strength(num_));
  }

  // ---------------------------------------------------------------------------
  // IRQ
  // ---------------------------------------------------------------------------

  template <typename Callable>
  auto set_irq_handler(Callable&& func) noexcept -> void
    requires std::invocable<IrqCallback, Gpio, IrqLevel>
  {
    callbacks_[num_] = std::forward<Callable>(func);
    configure_irq_callback_();
  }

  auto remove_irq_handler() noexcept -> void
  {
    callbacks_[num_] = nullptr;
  }

  auto set_irq_enabled(IrqLevel events, bool enabled) noexcept -> void
  {
    gpio_set_irq_enabled(num_, std::to_underlying(events), enabled);
  }

  auto enable_irq(IrqLevel events) noexcept -> void
  {
    set_irq_enabled(events, true);
  }

  auto disable_irq(IrqLevel events) noexcept -> void
  {
    set_irq_enabled(events, false);
  }

  auto set_dormant_irq_enabled(IrqLevel events, bool enabled) noexcept
  {
    gpio_set_dormant_irq_enabled(num_, std::to_underlying(events), enabled);
  }

  auto enable_dormant_irq(IrqLevel events) noexcept -> void
  {
    set_dormant_irq_enabled(events, true);
  }

  auto disable_dormant_irq(IrqLevel events) noexcept -> void
  {
    set_dormant_irq_enabled(events, false);
  }

  /**
   * @brief Default comparison operators.
   * @param rhs The other object to compare this to.
   */
  auto operator<=>(Gpio const& rhs) const = default;

private:

  // ---------------------------------------------------------------------------
  // Private member functions
  // ---------------------------------------------------------------------------

  /**
   * @brief Configures the main system gpio callback once.
   */
  auto configure_irq_callback_() noexcept -> void;

  /**
   * @brief Checks if any events occurred for a given GPIO number and calls the
   * registered event handler if one has be registered.
   * @param gpio_num The GPIO number.
   * @param events The raw events to pass to the callback.
   */
  static auto call_handler_(const std::size_t gpio_num,
                            const std::size_t events) noexcept -> void;

  /**
   * @brief The main system callback handler for GPIOs
   *
   * This dispatches and calls the event handlers for the individual GPIOs that
   * have been registered and are enabled.
   */
  static auto gpio_callback_handler_(void) -> void;


  // ---------------------------------------------------------------------------
  // Private member variables
  // ---------------------------------------------------------------------------

  /// Holds an IRQ callback.
  static inline
  std::array<IrqCallback, system::num_bank0_gpios> callbacks_{nullptr};

  /// The GPIO number.
  std::size_t num_{0};
};

  inline constinit auto GPIO_0  = Gpio{ 0};
  inline constinit auto GPIO_1  = Gpio{ 1};
  inline constinit auto GPIO_2  = Gpio{ 2};
  inline constinit auto GPIO_3  = Gpio{ 3};
  inline constinit auto GPIO_4  = Gpio{ 4};
  inline constinit auto GPIO_5  = Gpio{ 5};
  inline constinit auto GPIO_6  = Gpio{ 6};
  inline constinit auto GPIO_7  = Gpio{ 7};
  inline constinit auto GPIO_8  = Gpio{ 8};
  inline constinit auto GPIO_9  = Gpio{ 9};
  inline constinit auto GPIO_10 = Gpio{10};
  inline constinit auto GPIO_11 = Gpio{11};
  inline constinit auto GPIO_12 = Gpio{12};
  inline constinit auto GPIO_13 = Gpio{13};
  inline constinit auto GPIO_14 = Gpio{14};
  inline constinit auto GPIO_15 = Gpio{15};
  inline constinit auto GPIO_16 = Gpio{16};
  inline constinit auto GPIO_17 = Gpio{17};
  inline constinit auto GPIO_18 = Gpio{18};
  inline constinit auto GPIO_19 = Gpio{19};
  inline constinit auto GPIO_20 = Gpio{20};
  inline constinit auto GPIO_21 = Gpio{21};
  inline constinit auto GPIO_22 = Gpio{22};
  inline constinit auto GPIO_23 = Gpio{23};
  inline constinit auto GPIO_24 = Gpio{24};
  inline constinit auto GPIO_25 = Gpio{25};
  inline constinit auto GPIO_26 = Gpio{26};
  inline constinit auto GPIO_27 = Gpio{27};
  inline constinit auto GPIO_28 = Gpio{28};
  inline constinit auto GPIO_29 = Gpio{29};

} //namespace pico

#endif // PICO_CPP_GPIO_HPP
