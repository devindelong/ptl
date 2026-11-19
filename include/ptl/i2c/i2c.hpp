/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#include "ptl/bit.hpp"
#include "ptl/chrono.hpp"
#include "ptl/i2c/basic_i2c.hpp"
#include "ptl/i2c/i2c_error.hpp"
#include "ptl/i2c/i2c_timing.hpp"
#include "ptl/register/atomic.hpp"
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
 * @brief How a controller transfer begins.
 */
enum class I2cBegin : bool
{
   start,  ///< Send a START, addressing a new device
   restart ///< Send a repeated START, continuing a held transfer to the same device
};

/**
 * @brief How a controller transfer ends.
 */
enum class I2cEnd : bool
{
   stop, ///< Send a STOP and release the bus
   hold  ///< Keep the bus for a repeated START
};

/**
 * @brief Gets the register block base address of an I2C instance.
 *
 * Only I2C0 and I2C1 are specialized, so any other index fails to compile.
 *
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
struct I2cHardwareAddress;

template <>
struct I2cHardwareAddress<0> : std::integral_constant<std::uintptr_t, I2C0_BASE>
{
};

template <>
struct I2cHardwareAddress<1> : std::integral_constant<std::uintptr_t, I2C1_BASE>
{
};

/**
 * @brief The register block base address of an I2C instance.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
inline constexpr auto I2cHardwareAddress_v = I2cHardwareAddress<Index>::value;

/**
 * @brief Checks if the I2C index is within the valid range.
 * @tparam Index The I2C instance number.
 */
template <std::size_t Index>
concept valid_i2c_index = std::cmp_less(Index, system::num_i2cs);

/**
 * @brief An I2C controller (master).
 *
 * Adds the controller-only features (device address, data commands, aborts, SCL timing and the
 * transfers) and the parts that need other blocks (RESETS, clk_sys and the timer) to the
 * register-level interface in BasicI2c.
 *
 * @tparam Index The I2C instance number (0 for I2C0, 1 for I2C1).
 */
template <std::size_t Index>
   requires valid_i2c_index<Index>
class I2c : public BasicI2c<I2cHardwareAddress_v<Index>>
{
   // The register-level I2C interface this controller builds on.
   using Base = BasicI2c<I2cHardwareAddress_v<Index>>;
   using Reset = Resets<I2cResetBlock_v<Index>>;
   using Clock = chrono::AbsoluteClock;

   // The controller-only IC_CON bits, on top of BasicI2c::shared_control_bits: repeated STARTs
   // allowed. The role bits themselves are set by BasicI2c::set_mode().
   static constexpr auto control_role_bits = std::uint32_t{I2C_IC_CON_IC_RESTART_EN_BITS};

   // One entry in the TX FIFO: a byte to send, or a read request, plus whether to send a
   // repeated START before it and a STOP after it.
   struct DataCommandArgs
   {
      std::uint8_t data;
      bool restart{false};
      bool stop{false};
      bool is_read{false};
   };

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

   /**
    * @brief Asks the controller to abort the current transfer.
    *
    * The controller flushes the TX FIFO, sends STOP and raises TX_ABRT with ABRT_USER_ABRT once
    * the abort is complete. Only valid while enabled.
    */
   static auto abort() noexcept -> void
   {
      atomic_register_set(hw().enable, I2C_IC_ENABLE_ABORT_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Device address
   // ------------------------------------------------------------------------------------

   /**
    * @brief Sets the address the controller talks to.
    *
    * TAR can only be written while the block is disabled, so this disables the block, writes
    * the address and enables it again.
    *
    * @param address The 7-bit device address.
    * @return True on success, false if the block did not disable.
    */
   static auto set_address(std::uint8_t address) noexcept -> bool
   {
      auto success = disable();
      if (success)
      {
         hw().tar = address;
         Base::enable();
      }
      return success;
   }

   /**
    * @brief Gets the address the controller talks to.
    * @return The 7-bit device address.
    */
   [[nodiscard]] static auto address() noexcept -> std::uint8_t
   {
      return static_cast<std::uint8_t>(hw().tar & I2C_IC_TAR_IC_TAR_BITS);
   }

   // ------------------------------------------------------------------------------------
   // Data commands
   // ------------------------------------------------------------------------------------

   /**
    * @brief Writes one data command to the TX FIFO without checking for space.
    */
   static auto write_command(DataCommandArgs command) noexcept -> void
   {
      hw().data_cmd = build_data_command_(command);
   }

   /**
    * @brief Writes one data command to the TX FIFO if there is space.
    * @return True if the command was written, false if the TX FIFO was full.
    */
   [[nodiscard]] static auto try_write_command(DataCommandArgs command) noexcept -> bool
   {
      if (Base::transmit_buffer_full())
      {
         return false;
      }

      write_command(command);
      return true;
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
    * @param speed The bus speed, which sets the baud rate.
    * @return The actual baud rate, or I2cErrorCode::invalid_baudrate.
    */
   static auto init(I2cSpeed speed) noexcept -> I2cExpected<std::uint32_t>
   {
      Reset::restart();

      Base::set_control(control_role_bits);
      Base::set_mode(I2cMode::controller);

      // TX_EMPTY rises when the TX FIFO is empty, and RX_FULL when the RX FIFO holds one byte.
      Base::set_transmit_threshold(0);
      Base::set_receive_threshold(0);

      Base::enable_dma();

      return set_baudrate(std::to_underlying(speed));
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
    * @param baudrate The requested rate in Hz, up to I2cSpeed::fast_plus.
    * @return The actual baud rate, I2cErrorCode::invalid_baudrate if the rate cannot be produced,
    * or I2cErrorCode::timeout if the block did not disable.
    */
   static auto set_baudrate(std::uint32_t baudrate) noexcept -> I2cExpected<std::uint32_t>
   {
      // The timing registers can only be written while the block is disabled.
      if (not disable())
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::timeout});
      }

      // The I2C block is clocked from clk_sys.
      const auto result = write_scl_timing_(baudrate, clock_get_hz(clk_sys));
      Base::enable();
      return result;
   }

   /**
    * @brief Gets the SCL frequency the hardware produces, not counting bus rise and fall times.
    * @return The baud rate in Hz.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      return i2c_timing::actual_baudrate(
         clock_get_hz(clk_sys), hw().fs_scl_lcnt, hw().fs_scl_hcnt, Base::spike_filter());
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
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> && std::ranges::sized_range<R>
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
         write_command(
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
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> && std::ranges::sized_range<R>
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
      requires std::same_as<std::ranges::range_value_t<R>, std::byte> && std::ranges::sized_range<R>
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
         write_command(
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
   [[nodiscard]] static auto
   read(std::uint8_t address, I2cBegin begin = I2cBegin::start, I2cEnd end = I2cEnd::stop) noexcept
      -> I2cExpected<std::array<std::byte, N>>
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

   // Builds the IC_DATA_CMD value for one data command.
   [[nodiscard]] static constexpr auto build_data_command_(DataCommandArgs command) noexcept
      -> std::uint32_t
   {
      auto bit_if = [](bool cond, std::uint32_t index)
      { return set_bits_if<std::uint32_t>(0, cond, index); };

      return bit_if(command.restart, I2C_IC_DATA_CMD_RESTART_MSB) |
             bit_if(command.stop, I2C_IC_DATA_CMD_STOP_MSB) |
             bit_if(command.is_read, I2C_IC_DATA_CMD_CMD_MSB) |
             static_cast<std::uint32_t>(command.data);
   }

   // Sets the SCL frequency as close as possible to the requested rate. The cycles the hardware
   // adds to each SCL period are allowed for, so the actual rate differs from the requested one
   // only by rounding to a whole number of clock cycles. The block must be disabled; writes while
   // enabled are ignored by the hardware. Returns the actual rate, or invalid_baudrate if the rate
   // cannot be produced from clock_hz.
   [[nodiscard]] static auto
   write_scl_timing_(std::uint32_t baudrate, std::uint32_t clock_hz) noexcept
      -> I2cExpected<std::uint32_t>
   {
      if (baudrate == 0 or baudrate > i2c_timing::fast_plus.baudrate)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }

      // Every time below is a count of cycles of the clock that drives the I2C block.

      // Cycles in one SCL period: clock_hz / baudrate, rounded to the nearest cycle by adding
      // half the divisor first. At 150 MHz and 400 kHz this is 375.
      const auto period = (clock_hz + baudrate / 2) / baudrate;

      // Turn the period into register values, allowing for the cycles the hardware adds; see
      // i2c_timing::scl_counts. For 375 cycles that is 224 low, 129 high and a spike filter of 14.
      const auto counts = i2c_timing::scl_counts(period);
      if (not counts)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }
      const auto [low, high, spike_filter] = *counts;

      // SDA must keep its value after SCL starts to fall, until SCL has finished falling. The
      // specification allows a fall to take 300 ns, or 120 ns on a fast-mode-plus bus, so SDA is
      // held for that long.
      const auto hold_time = (baudrate < i2c_timing::fast_plus.baudrate)
                                ? i2c_timing::fast.max_fall_time
                                : i2c_timing::fast_plus.max_fall_time;
      const auto hold = i2c_timing::cycles_for(clock_hz, hold_time);

      // The hold has to end before SCL rises again, or the rate is too fast for this clock.
      if (hold > low - i2c_timing::sda_hold_margin)
      {
         return std::unexpected(I2cError{.code = I2cErrorCode::invalid_baudrate});
      }

      // The fast-mode speed setting is used for every rate, so the fast-mode (FS) count registers
      // are the ones in use, including for standard mode and fast-mode plus.
      hw().fs_scl_hcnt = high;
      hw().fs_scl_lcnt = low;
      Base::set_spike_filter(spike_filter);
      Base::set_transmit_hold(hold);

      return i2c_timing::actual_baudrate(clock_hz, low, high, spike_filter);
   }

   // Waits until any of the raw interrupt bits is set. Returns false if the deadline passed first.
   [[nodiscard]] static auto
   wait_until_(std::uint32_t raw_bits, Clock::time_point deadline) noexcept -> bool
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
         // The parameter hides address(), so name the class.
         if (address != I2c::address())
         {
            return std::unexpected(I2cError{.code = I2cErrorCode::restart_address_mismatch});
         }
         return {};
      }

      if (not set_address(address))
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

      abort();
      const auto released = wait_for_(I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS, ABORT_TIME);
      Base::clear_abort();

      return {
         .code = released ? I2cErrorCode::timeout : I2cErrorCode::bus_stuck,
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
