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
#include <expected>
#include <ranges>
#include <span>
#include <tuple>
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
   /**
    * @brief Disables the I2C block and waits for it to shut down.
    *
    * The block only shuts down once the controller has finished on the bus, which is some time
    * after the STOP of the last transfer. The RP2350 datasheet (section 12.2.10.3) says to allow
    * 10 polls spaced 10 bit periods apart; at 100 kHz that is 10 * 10 * 10 us = 1 ms.
    *
    * @return True if the block is disabled, false if it was still enabled after the wait.
    */
   static auto disable() noexcept -> bool
   {
      static constexpr auto WAIT_TIME = std::chrono::milliseconds{1};
      return try_disable_for_(WAIT_TIME);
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

      // TX_EMPTY rises when the TX FIFO is empty, and RX_FULL when the RX FIFO holds one byte.
      hw().tx_tl = 0;
      hw().rx_tl = 0;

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
    * @param baudrate The requested rate in Hz, up to I2cMode::fast_plus.
    * @return The actual baud rate, I2cErrorCode::invalid_baudrate if the rate cannot be produced, or I2cErrorCode::timeout if
    * the block did not disable.
    */
   static auto set_baudrate(std::uint32_t baudrate) noexcept -> I2cExpected<std::uint32_t>
   {
      // The timing registers can only be written while the block is disabled.
      if (not disable())
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::timeout});
      }

      // The I2C block is clocked from clk_sys.
      const auto result = Base::set_baudrate(baudrate, clock_get_hz(clk_sys));
      Base::enable();
      return result;
   }

   /**
    * @brief Gets the current SCL frequency.
    * @return The baud rate in Hz.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      return Base::baudrate(clock_get_hz(clk_sys));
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
    * @return Nothing on success, otherwise the error. Its bytes_transferred is the number of
    * bytes the device acknowledged.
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
      if (std::ranges::empty(data))
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_length});
      }

      if (auto ready = begin_(address, begin); not ready)
      {
         return ready;
      }

      // Bytes go out one at a time, so the index of a failed byte is the number acknowledged.
      const auto last = std::ranges::ssize(data) - 1;
      for (auto [index, byte] : std::views::enumerate(data))
      {
         Base::write_command(
            {.data = std::to_integer<std::uint8_t>(byte),
             .restart = (index == 0) and (begin == I2cBegin::restart),
             .stop = (index == last) and (end == I2cEnd::stop)});

         // TX_EMPTY rises once the byte has been sent and answered, or the transfer has aborted.
         const auto sent = static_cast<std::size_t>(index);
         if (not wait_until_(I2C_IC_RAW_INTR_STAT_TX_EMPTY_BITS, deadline))
         {
            return std::unexpected(time_out_(sent));
         }
         if (Base::raw_interrupts() & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS)
         {
            return std::unexpected(abort_(sent, deadline));
         }
      }

      // Wait for the STOP, so the bus is free when this returns.
      if (end == I2cEnd::stop and not wait_until_(I2C_IC_RAW_INTR_STAT_STOP_DET_BITS, deadline))
      {
         return std::unexpected(time_out_(std::ranges::size(data)));
      }
      return {};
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
    * @return Nothing on success, otherwise the error. Its bytes_transferred is the number of
    * bytes received.
    */
   static auto read_until(
      std::uint8_t address,
      std::span<std::byte> data,
      Clock::time_point deadline,
      I2cBegin begin = I2cBegin::start,
      I2cEnd end = I2cEnd::stop) noexcept -> I2cExpected<void>
   {
      if (data.empty())
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_length});
      }

      if (auto ready = begin_(address, begin); not ready)
      {
         return ready;
      }

      // Bytes are requested one at a time, so the index of a failed byte is the number received.
      const auto last = std::ranges::ssize(data) - 1;
      for (auto [index, byte] : std::views::enumerate(data))
      {
         Base::write_command(
            {.data = 0,
             .restart = (index == 0) and (begin == I2cBegin::restart),
             .stop = (index == last) and (end == I2cEnd::stop),
             .is_read = true});

         // RX_FULL rises once the byte has arrived; TX_ABRT if the device did not answer.
         const auto received = static_cast<std::size_t>(index);
         if (not wait_until_(
                I2C_IC_RAW_INTR_STAT_RX_FULL_BITS | I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS, deadline))
         {
            return std::unexpected(time_out_(received));
         }
         if (Base::raw_interrupts() & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS)
         {
            return std::unexpected(abort_(received, deadline));
         }
         byte = Base::read_raw();
      }

      // Wait for the STOP, so the bus is free when this returns.
      if (end == I2cEnd::stop and not wait_until_(I2C_IC_RAW_INTR_STAT_STOP_DET_BITS, deadline))
      {
         return std::unexpected(time_out_(data.size()));
      }
      return {};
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
   [[nodiscard]] static auto wait_until_(std::uint32_t raw_bits, Clock::time_point deadline) noexcept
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

   // Waits until any of the raw interrupt bits is set. Returns false if the timeout passed first.
   [[nodiscard]] static auto wait_for_(std::uint32_t raw_bits, Clock::duration timeout) noexcept
      -> bool
   {
      return wait_until_(raw_bits, Clock::now() + timeout);
   }

   // Gets ready to address a device. A START retargets the controller; a repeated START continues
   // a held transfer, so it has to be to the same device.
   [[nodiscard]] static auto begin_(std::uint8_t address, I2cBegin begin) noexcept
      -> I2cExpected<void>
   {
      if (Base::is_reserved_address(address))
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_address});
      }

      if (begin == I2cBegin::restart)
      {
         if (address != Base::target())
         {
            return std::unexpected(I2cError{.code = I2cErrorCode::restart_address_mismatch});
         }
         return {};
      }

      if (not set_target(address))
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::timeout});
      }
      Base::clear_stop_detected();
      return {};
   }

   // Cleans up after the hardware aborted a transfer and reports why it did.
   [[nodiscard]] static auto abort_(std::size_t transferred, Clock::time_point deadline) noexcept
      -> I2cError
   {
      const auto source = Base::abort_source();
      Base::clear_abort();

      // The controller sends a STOP after a NACK. Wait for it, so the bus is free on return.
      std::ignore = wait_until_(I2C_IC_RAW_INTR_STAT_STOP_DET_BITS, deadline);

      auto code = I2cErrorCode::aborted;
      if (source & I2C_IC_TX_ABRT_SOURCE_ABRT_7B_ADDR_NOACK_BITS)
      {
         code = I2cErrorCode::address_nack;
      }
      else if (source & I2C_IC_TX_ABRT_SOURCE_ABRT_TXDATA_NOACK_BITS)
      {
         code = I2cErrorCode::data_nack;
      }
      else if (source & I2C_IC_TX_ABRT_SOURCE_ARB_LOST_BITS)
      {
         code = I2cErrorCode::arbitration_lost;
      }
      return {.code = code, .bytes_transferred = transferred, .abort_source = source};
   }

   // Gives up on a transfer that ran past its deadline: asks the hardware to abort it and
   // release the bus.
   [[nodiscard]] static auto time_out_(std::size_t transferred) noexcept -> I2cError
   {
      static constexpr auto ABORT_TIME = std::chrono::milliseconds{1};

      Base::abort();
      const auto released = wait_for_(I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS, ABORT_TIME);
      Base::clear_abort();

      return {.code = released ? I2cErrorCode::timeout : I2cErrorCode::bus_stuck,
              .bytes_transferred = transferred};
   }

   // Disables the block and waits for it to take effect. Returns false if the timeout passed.
   [[nodiscard]] static auto try_disable_for_(Clock::duration timeout) noexcept -> bool
   {
      const auto deadline = Clock::now() + timeout;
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
