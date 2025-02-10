/**
 * @file Gpio.cpp
 * @brief This file adds a modern c++ interface to hardware gpio in pico-sdk.
 * @author Devin DeLong
 * @date 2025-01-11 (yyyy-mm-dd)
 *
 * @copyright Copyright (c) 2025, Devin DeLong
 *            See the LICENSE file for details.
 */

#include "pico/Gpio.hpp"

// pico-sdk
#include "hardware/structs/io_bank0.h"
#include "hardware/irq.h"

#include <limits>
#include <type_traits>
#include <ranges>

namespace pico
{
  using irq_register_type = std::remove_extent_t<decltype(io_bank0_hw_t::intr)>;

  static constexpr
  auto IRQ_EVENTS_PER_GPIO = std::size_t{4};

  static constexpr
  auto IRQ_REGISTER_COUNT = std::extent_v<decltype(io_bank0_hw_t::intr)>;

  static constexpr
  auto IRQ_REGISTER_SIZE_BYTES = sizeof(decltype(io_bank0_hw_t::intr));

  static constexpr
  auto IRQ_REGISTER_SIZE_BITS =
    IRQ_REGISTER_SIZE_BYTES * std::numeric_limits<unsigned char>::digits;

  static constexpr
  auto IRQ_GPIOS_PER_REGISTER = IRQ_REGISTER_SIZE_BITS / IRQ_EVENTS_PER_GPIO;


  /**
   * @brief Gets the index of the register array for the register that contains
   * the GPIO
   * @param gpio_num The GPIO number.
   * @return The index into the register array for the register that contains
   * the GPIO
   */
  [[nodiscard]]
  static constexpr auto get_irq_register_index(std::size_t gpio_num) noexcept
    -> std::size_t
  {
    // Divides by 8, since there are 8 GPIOs per register.
    return gpio_num / IRQ_GPIOS_PER_REGISTER;
  }

  /**
   * @brief Gets the bit offset in the GPIO register for the given GPIO.
   * @param gpio_num The GPIO number.
   * @return The bit offset in the GPIO register for the given GPIO.
   */
  [[nodiscard]]
  static constexpr auto get_irq_register_offset(std::size_t gpio_num) noexcept
    -> std::size_t
  {
    // (gpio % 8) * 4
    return (gpio_num % IRQ_GPIOS_PER_REGISTER) * IRQ_EVENTS_PER_GPIO;
  }

  /**
   * @brief Gets the register bit mask for the GPIO.
   * @param gpio_num The GPIO number.
   * @return The register bit mask for the GPIO.
   */
  [[nodiscard]]
  static constexpr auto get_irq_events_mask(std::size_t gpio_num) noexcept
    -> std::remove_cvref_t<irq_register_type>
  {
    auto val = static_cast<irq_register_type>(
      GpioIrqLevel::Low | GpioIrqLevel::High | GpioIrqLevel::Rising |
      GpioIrqLevel::Falling);
    return val << get_irq_register_offset(gpio_num);
  }

  /**
   * @brief Gets the IRQ control register for the current MCU core.
   *
   * Each MCU core has its own IRQ ocntrol register. This function returns the control
   * register for the current core that the code is running on.
   *
   * @return A reference to the IRQ control register for the current MCU core.
   */
  [[nodiscard]]
  static constexpr auto get_irq_control_register() noexcept
    -> io_bank0_irq_ctrl_hw_t&
  {
    return get_core_num() ?
      io_bank0_hw->proc1_irq_ctrl : io_bank0_hw->proc0_irq_ctrl;
  }

  /**
   * @brief
   * @param gpio_num The GPIO number.
   * @return
   */
  [[nodiscard]]
  static constexpr auto get_irq_events(std::size_t gpio_num) noexcept
    -> std::remove_cvref_t<irq_register_type>
  {
    auto& irq_ctrl_base = get_irq_control_register();
    auto reg = irq_ctrl_base.ints[get_irq_register_index(gpio_num)];
    auto mask = get_irq_events_mask(gpio_num);
    return (mask & reg) >> get_irq_register_offset(gpio_num);
  }

   /**
   * @brief
   * @param gpio_num The GPIO number.
   * @return
   */
  static constexpr auto acknowledge_irq(std::size_t gpio_num) noexcept
  {
    check_gpio_param(gpio_num);
    auto index = get_irq_register_index(gpio_num);
    io_bank0_hw->intr[index] = get_irq_events_mask(gpio_num);
  }

  /**
   * @brief
   * @param gpio_num The GPIO number.
   * @return
   */
  auto Gpio::configure_irq_callback_() noexcept -> void
  {
    static auto is_configured = bool{false};
    if (!is_configured)
    {
      irq_add_shared_handler(IO_IRQ_BANK0,
                             gpio_callback_handler_,
                             GPIO_IRQ_CALLBACK_ORDER_PRIORITY);
      is_configured = true;
    }
  }

  /**
   * @brief
   * @param gpio_num The GPIO number.
   * @return
   */
  auto Gpio::check_and_call_handler_(std::size_t gpio_num) noexcept
  {
    if (auto events = get_irq_events(gpio_num); events)
    {
      // Set acknowledge and call callback for gpio.
      acknowledge_irq(gpio_num);
      if (auto& func = callbacks_[gpio_num]; func != nullptr)
      {
        func(Gpio{gpio_num}, static_cast<IrqLevel>(events));
      }
    }
  }

  /**
   * @brief
   * @param gpio_num The GPIO number.
   * @return
   */
  auto Gpio::gpio_callback_handler_(void) -> void
  {
    auto& irq_ctrl_base = get_irq_control_register();
    for (auto gpio_num : std::views::iota(0uz, system::num_bank0_gpios))
    {
      check_and_call_handler_(gpio_num);
    }
  }
}
