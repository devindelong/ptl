/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/chrono.hpp"
#include "ptl/i2c/basic_i2c.hpp"
#include "ptl/i2c/i2c_error.hpp"
#include "ptl/resets/resets.hpp"
#include "ptl/system.hpp"

#include <hardware/clocks.h>
#include <hardware/regs/addressmap.h>
#include <hardware/structs/i2c.h>

#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace ptl
{

/**
 * @brief Gets the register block base address of an I2C instance.
 *
 * Only I2C0 and I2C1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
struct i2c_hardware_address;

template <>
struct i2c_hardware_address<0> : std::integral_constant<std::uintptr_t, I2C0_BASE>
{
};

template <>
struct i2c_hardware_address<1> : std::integral_constant<std::uintptr_t, I2C1_BASE>
{
};

/**
 * @brief The register block base address of an I2C instance.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
inline constexpr auto i2c_hardware_address_v = i2c_hardware_address<Index>::value;

/**
 * @brief Checks if the I2C index is within the valid range.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
concept valid_i2c_index = std::cmp_less(Index, system::num_i2cs);

template <std::size_t Index>
   requires valid_i2c_index<Index>
class I2cController : public BasicI2c<i2c_hardware_address_v<Index>>
{
   // The register-level I2C interface this controller builds on.
   using Base = BasicI2c<i2c_hardware_address_v<Index>>;
   using Reset = Resets<i2c_reset_block_v<Index>>;
   using Clock = chrono::absolute_clock;

public:
   static auto disable() noexcept -> bool
   {
      static constexpr auto WAIT_TIME = std::chrono::microseconds{10};
      return try_disable_until_(Clock::now() + WAIT_TIME);
   }

   static auto set_target(std::uint8_t address) noexcept -> bool
   {
      auto success = disable();
      if (success)
      {
         Base::set_target(address);
         Base::enable();
      }
      return success;
   }

   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   /**
    * @brief Resets the I2C block and configures it as a controller.
    *
    * Uses fast-mode timing with 7-bit addressing and repeated starts enabled, and enables the
    * DMA requests.
    *
    * @param mode The bus speed, which sets the baud rate.
    * @return The actual baud rate, or I2cErrorCode::invalid_baudrate.
    */
   static auto init(I2cMode mode) noexcept -> I2cExpected<std::uint32_t>
   {
      Reset::restart();

      hw().con = (I2C_IC_CON_SPEED_VALUE_FAST << I2C_IC_CON_SPEED_LSB) |
                 I2C_IC_CON_MASTER_MODE_BITS | I2C_IC_CON_IC_SLAVE_DISABLE_BITS |
                 I2C_IC_CON_IC_RESTART_EN_BITS | I2C_IC_CON_TX_EMPTY_CTRL_BITS;

      Base::enable_dma();

      return set_baudrate(std::to_underlying(mode));
   }

   /**
    * @brief Holds the I2C block in reset.
    */
   static auto deinit() noexcept -> void { Reset::hold(); }

   // ------------------------------------------------------------------------------------
   // Baud rate
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the SCL frequency as close as possible to the requested rate.
    *
    * The bus must be idle. The timing is derived from clk_sys, so call this again after
    * changing clk_sys.
    *
    * @param baudrate The requested rate in Hz, up to I2cConfig::fast_mode_plus_hz.
    * @return The actual baud rate, I2cErrorCode::invalid_baudrate if the rate cannot be produced,
    * or I2cErrorCode::timeout if the block did not disable.
    */
   static auto set_baudrate(std::uint32_t baudrate) noexcept -> I2cExpected<std::uint32_t>
   {
      // add me
   }

   /**
    * @brief Gets the current SCL frequency.
    * @return The baud rate in Hz.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      return clock_get_hz(clk_sys) / (hw().fs_scl_hcnt + hw().fs_scl_lcnt);
   }

   // ------------------------------------------------------------------------------------
   // Write
   // ------------------------------------------------------------------------------------

   /**
    * @brief Writes bytes to a device, giving up at a deadline.
    *
    * @param address The 7-bit device address.
    * @param data The bytes to write. Must not be empty.
    * @param deadline When to give up.
    * @param begin Whether to send a START or a repeated START first.
    * @param end Whether to send a STOP afterwards or hold the bus.
    * @return Nothing on success, otherwise the error.
    */
   template <std::ranges::input_range R>
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> &&
               std::ranges::sized_range<R>
   static auto write_until(
      std::uint8_t address,
      R&& data,
      Clock::time_point deadline,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
   }

   /**
    * @brief Writes bytes to a device, giving up after a timeout.
    *
    * See write_until().
    */
   template <std::ranges::input_range R>
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> &&
               std::ranges::sized_range<R>
   static auto write_for(
      std::uint8_t address,
      R&& data,
      Clock::duration timeout,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      return write_until(address, data, Clock::now() + timeout, begin, end);
   }

   /**
    * @brief Writes bytes to a device, waiting as long as it takes.
    *
    * See write_until().
    */
   template <std::ranges::input_range R>
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> &&
               std::ranges::sized_range<R>
   static auto write(
      std::uint8_t address,
      R&& data,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      return write_until(address, data, Clock::time_point::max(), begin, end);
   }

   // ------------------------------------------------------------------------------------
   // Read
   // ------------------------------------------------------------------------------------

   /**
    * @brief Reads bytes from a device, giving up at a deadline.
    *
    * Reads exactly data.size() bytes.
    *
    * @param address The 7-bit device address.
    * @param data Where to put the bytes. Must not be empty.
    * @param deadline When to give up.
    * @param begin Whether to send a START or a repeated START first.
    * @param end Whether to send a STOP afterwards or hold the bus.
    * @return Nothing on success, otherwise the error.
    */
   static auto read_until(
      std::uint8_t address,
      std::span<std::byte> data,
      Clock::time_point deadline,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
   }

   /**
    * @brief Reads N bytes from a device, giving up at a deadline.
    *
    * See read_until().
    */
   template <std::size_t N>
   [[nodiscard]] static auto read_until(
      std::uint8_t address,
      Clock::time_point deadline,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<std::array<std::byte, N>>
   {
      auto result = std::array<std::byte, N>{};
      return read_until(address, result, deadline, begin, end).transform([&] { return result; });
   }

   /**
    * @brief Reads bytes from a device, giving up after a timeout.
    *
    * See read_until().
    */
   static auto read_for(
      std::uint8_t address,
      std::span<std::byte> data,
      Clock::duration timeout,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      return read_until(address, data, Clock::now() + timeout, begin, end);
   }

   /**
    * @brief Reads N bytes from a device, giving up after a timeout.
    *
    * See read_until().
    */
   template <std::size_t N>
   [[nodiscard]] static auto read_for(
      std::uint8_t address,
      Clock::duration timeout,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<std::array<std::byte, N>>
   {
      return read_until<N>(address, Clock::now() + timeout, begin, end);
   }

   /**
    * @brief Reads bytes from a device, waiting as long as it takes.
    *
    * See read_until().
    */
   static auto read(
      std::uint8_t address,
      std::span<std::byte> data,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      return read_until(address, data, Clock::time_point::max(), begin, end);
   }

   /**
    * @brief Reads N bytes from a device, waiting as long as it takes.
    *
    * See read_until().
    */
   template <std::size_t N>
   [[nodiscard]] static auto read(
      std::uint8_t address,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<std::array<std::byte, N>>
   {
      return read_until<N>(address, Clock::time_point::max(), begin, end);
   }

   // ------------------------------------------------------------------------------------
   // Probe
   // ------------------------------------------------------------------------------------

   /**
    * @brief Checks whether a device acknowledges its address, by reading one byte from it.
    *
    * See read_until().
    */
   [[nodiscard]] static auto probe_for(
      std::uint8_t address,
      Clock::duration timeout,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      auto byte = std::array<std::byte, 1>{};
      return read_for(address, byte, timeout, begin, end);
   }

private:
   [[nodiscard]] static auto hw() noexcept -> i2c_hw_t& { return Base::hw(); }

   // Waits until any of the raw interrupt bits is set. Returns false if the deadline passed first.
   [[nodiscard]] static auto wait_for_(std::uint32_t raw_bits, Clock::time_point deadline) noexcept
      -> bool
   {
      while (not(Base::raw_interrupts() & raw_bits))
      {
         if (Clock::now() >= deadline)
         {
            return static_cast<bool>(Base::raw_interrupts() & raw_bits);
         }
      }
      return true;
   }

   // Disables the block and waits for it to take effect. Returns false if the deadline passed.
   [[nodiscard]] static auto try_disable_until_(Clock::time_point deadline) noexcept -> bool
   {
      Base::disable();
      while (Base::is_enabled())
      {
         if (Clock::now() >= deadline)
         {
            return not Base::is_enabled();
         }
      }
      return true;
   }
};

} // namespace ptl
