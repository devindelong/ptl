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
#include "ptl/clocks.hpp"
#include "ptl/register/address.hpp"
#include "ptl/resets/resets.hpp"
#include "ptl/system.hpp"
#include "ptl/uart/basic_uart.hpp"
#include "ptl/uart/uart_enums.hpp"

#include <hardware/regs/intctrl.h>
#include <hardware/structs/uart.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>

namespace ptl
{

// ----------------------------------------------------------------------
// UART baud rate bounds (clk_peri = 150 MHz, the RP2350 SDK default)
// ----------------------------------------------------------------------
//
// baud = clk_peri / (16 * (IBRD + FBRD / 64)), with IBRD in [1, 65535]
// and FBRD in [0, 63].
//
// Min baud: 150 MHz / (16 * 65535.98) =     143 Hz
// Max baud: 150 MHz / (16 * 1)        = 9,375,000 Hz
//
// The 1/64 fractional divider keeps the error of the common rates
// (9600 to 921,600) under 0.01%.
// ----------------------------------------------------------------------

/**
 * @brief Convenient method for configuring the UART.
 */
struct UartConfig
{
   static constexpr auto default_baud_rate = std::uint32_t{115'200};

   std::uint32_t baudrate_hz{default_baud_rate};
   std::uint8_t data_bits{8};
   UartParity parity{UartParity::none};
   UartStopBits stop_bits{UartStopBits::one};
   UartFlowControl flow_control{UartFlowControl::none};
};

/**
 * @brief Checks if the UART index is within the valid range.
 * @tparam Index The UART instance number.
 */
template <std::size_t Index>
concept valid_uart_index = std::cmp_less(Index, system::num_uarts);

/**
 * @brief A UART.
 *
 * Adds the parts that need other blocks (RESETS and clk_peri for the baud rate) to the
 * register-level interface in BasicUart.
 *
 * @code
 * using Uart = ptl::Uart<0>;
 * using UartPins = ptl::GpioGroup<0, 1>; // TX, RX
 *
 * UartPins::set_function(ptl::GpioFunction::uart);
 * Uart::init({.baudrate_hz = 9600});
 * Uart::enable();
 *
 * Uart::write(std::byte{'A'});
 * if (auto byte = Uart::read())
 * {
 *    // use *byte
 * }
 * @endcode
 *
 * @tparam Index The UART instance number (0 for UART0, 1 for UART1).
 */
template <std::size_t Index>
   requires valid_uart_index<Index>
class Uart : public BasicUart<UartHardwareAddress_v<Index>>
{
   // The register-level UART interface this builds on.
   using Base = BasicUart<UartHardwareAddress_v<Index>>;
   using Reset = UartReset<Index>;
   using Clock = chrono::AbsoluteClock;

   template <typename T>
   using Expected = Base::template Expected<T>;

   // IBRD is 16 bits, but 0 is not allowed; FBRD is 6 bits.
   static constexpr auto IBRD_MIN = std::uint32_t{1};
   static constexpr auto IBRD_MAX = std::uint32_t{0xFFFF};
   static constexpr auto FBRD_MAX = std::uint32_t{0x3F};

public:
   /// The UART's interrupt line, for ptl::Irq. Every interrupt source raises it.
   static constexpr auto irq = static_cast<std::uint32_t>(UART0_IRQ + Index);
   static_assert(UART1_IRQ == UART0_IRQ + 1, "the UART interrupt numbers must be consecutive");

   /**
    * @brief Resets the UART and configures it.
    *
    * Enables the FIFOs and the DMA requests. TX and RX are enabled, but the UART itself is not;
    * call enable() before use.
    *
    * @param config The baud rate, frame format and flow control.
    * @return The actual baud rate.
    */
   static auto init(UartConfig const& config = {}) noexcept -> std::uint32_t
   {
      Reset::restart();

      const auto baudrate = configure(config);
      Base::enable_fifos();
      Base::enable_dma();

      return baudrate;
   }

   /**
    * @brief Reconfigures the UART with different settings.
    *
    * Waits for the TX FIFO to drain first if the UART is enabled; see BasicUart::set_format().
    *
    * @param config The baud rate, frame format and flow control.
    * @return The actual baud rate.
    */
   static auto configure(UartConfig const& config) noexcept -> std::uint32_t
   {
      Base::set_flow_control(config.flow_control);
      // set_format() writes LCR_H, which also latches the baud rate set here.
      const auto baudrate = write_baudrate_dividers_(config.baudrate_hz);
      Base::set_format(config.data_bits, config.parity, config.stop_bits);
      return baudrate;
   }

   /**
    * @brief Holds the UART in reset.
    */
   static auto deinit() noexcept -> void { Reset::hold(); }

   /**
    * @brief Gets the current baud rate.
    * @return The baud rate.
    */
   [[nodiscard]] static auto baudrate() noexcept -> std::uint32_t
   {
      return calc_baudrate_(clock_frequency_(), hw().ibrd, hw().fbrd);
   }

   /**
    * @brief Sets the baud rate to the closest one the dividers can produce.
    *
    * Waits for the TX FIFO to drain first if the UART is enabled; see BasicUart::set_format().
    *
    * @param baudrate The requested baud rate, between clk_peri / (16 * 65536) and clk_peri / 16.
    * @return The actual baud rate.
    */
   static auto set_baudrate(std::uint32_t baudrate) noexcept -> std::uint32_t
   {
      const auto actual = write_baudrate_dividers_(baudrate);
      // The new dividers only take effect on a write to LCR_H.
      Base::write_line_control_(0, 0);
      return actual;
   }

   // ------------------------------------------------------------------------------------
   // Transfers with a timeout
   //
   // BasicUart::write() and read() wait forever, which they can: with CTS flow control the
   // other end decides when the TX FIFO drains, and nothing may ever arrive on RX. These give
   // up instead. They try once even if the deadline has passed, like try_write() and
   // try_read().
   // ------------------------------------------------------------------------------------

   /**
    * @brief Writes a data frame, waiting for room in the TX FIFO until a deadline.
    *
    * Returns once the frame is in the FIFO, not once it is sent; see flush().
    *
    * @param value The data frame to write.
    * @param deadline When to give up.
    * @return True if the frame was written, false if the TX FIFO was still full at the deadline.
    */
   static auto try_write_until(std::byte value, Clock::time_point deadline) noexcept -> bool
   {
      while (not Base::try_write(value))
      {
         if (Clock::now() >= deadline)
         {
            return false;
         }
      }
      return true;
   }

   /**
    * @brief Writes a data frame, waiting for room in the TX FIFO for up to a timeout.
    *
    * See try_write_until().
    *
    * @param value The data frame to write.
    * @param timeout How long to wait.
    * @return True if the frame was written, false if the TX FIFO stayed full.
    */
   static auto try_write_for(std::byte value, Clock::duration timeout) noexcept -> bool
   {
      return try_write_until(value, Clock::now() + timeout);
   }

   /**
    * @brief Writes data frames, waiting for room in the TX FIFO as needed until a deadline.
    *
    * Stops at the first frame that cannot be written by the deadline. Returns once the last frame
    * written is in the FIFO, not once it is sent; see flush().
    *
    * @param data The data frames to write.
    * @param deadline When to give up.
    * @return The number of frames written, from the start of @p data. Equal to its size if all
    * of them were written.
    */
   template <std::ranges::input_range R>
      requires uart_data_range<R>
   static auto try_write_until(R&& data, Clock::time_point deadline) noexcept -> std::size_t
   {
      auto written = std::size_t{0};
      for (auto value : data)
      {
         if (not try_write_until(value, deadline))
         {
            break;
         }
         ++written;
      }
      return written;
   }

   /**
    * @brief Writes data frames, waiting for room in the TX FIFO for up to a timeout in all.
    *
    * See try_write_until(). The timeout covers the whole range, not each frame.
    *
    * @param data The data frames to write.
    * @param timeout How long to wait.
    * @return The number of frames written, from the start of @p data.
    */
   template <std::ranges::input_range R>
      requires uart_data_range<R>
   static auto try_write_for(R&& data, Clock::duration timeout) noexcept -> std::size_t
   {
      return try_write_until(std::forward<R>(data), Clock::now() + timeout);
   }

   /**
    * @brief Reads a data frame, waiting until one arrives or a deadline passes.
    *
    * See BasicUart::try_read() for the errors a frame can carry.
    *
    * @param deadline When to give up.
    * @return The data frame, a UartError with only @c empty set if none arrived by the deadline,
    * or the errors recorded with the frame.
    */
   [[nodiscard]] static auto try_read_until(Clock::time_point deadline) noexcept
      -> Expected<std::byte>
   {
      while (Base::receive_buffer_empty())
      {
         if (Clock::now() >= deadline)
         {
            return std::unexpected{UartError{.empty = true}};
         }
      }
      return Base::try_read();
   }

   /**
    * @brief Reads a data frame, waiting for up to a timeout for one to arrive.
    *
    * See try_read_until().
    *
    * @param timeout How long to wait.
    * @return The data frame, a UartError with only @c empty set if none arrived in time, or the
    * errors recorded with the frame.
    */
   [[nodiscard]] static auto try_read_for(Clock::duration timeout) noexcept -> Expected<std::byte>
   {
      return try_read_until(Clock::now() + timeout);
   }

   /**
    * @brief Reads N data frames, waiting until they all arrive or a deadline passes.
    *
    * The deadline covers all N frames, not each one. If it passes, or a frame carries errors, the
    * frames already read are lost.
    *
    * @tparam N The number of frames to read.
    * @param deadline When to give up.
    * @return The frames, a UartError with only @c empty set if they did not all arrive by the
    * deadline, or the errors recorded with the first bad frame.
    */
   template <std::size_t N>
   [[nodiscard]] static auto try_read_until(Clock::time_point deadline) noexcept
      -> Expected<ByteArray<N>>
   {
      return Base::template read_array_<N>([deadline] { return try_read_until(deadline); });
   }

   /**
    * @brief Reads N data frames, waiting for up to a timeout in all for them to arrive.
    *
    * See try_read_until().
    *
    * @tparam N The number of frames to read.
    * @param timeout How long to wait.
    * @return The frames, a UartError with only @c empty set if they did not all arrive in time,
    * or the errors recorded with the first bad frame.
    */
   template <std::size_t N>
   [[nodiscard]] static auto try_read_for(Clock::duration timeout) noexcept
      -> Expected<ByteArray<N>>
   {
      return try_read_until<N>(Clock::now() + timeout);
   }

private:
   /**
    * @brief Gets the frequency of clk_peri, which clocks the UART.
    *
    * The SDK runs clk_peri from the crystal and PLLs, so its frequency is always known. It is
    * unknown only if something switched it to the ROSC or a GPIN pin.
    */
   [[nodiscard]] static auto clock_frequency_() noexcept -> std::uint32_t
   {
      const auto hz = Clocks::frequency(ClockGenerator::peri);
      assert(hz.has_value());
      return hz.value_or(0);
   }

   [[nodiscard]] static auto hw() noexcept -> uart_hw_t& { return Base::hw(); }

   /**
    * @brief Writes IBRD and FBRD. They take effect on the next write to LCR_H.
    * @return The baud rate they produce.
    */
   static auto write_baudrate_dividers_(std::uint32_t baudrate) noexcept -> std::uint32_t
   {
      const auto clock_freq = clock_frequency_();
      const auto [ibrd, fbrd] = calc_baudrate_dividers_(baudrate, clock_freq);

      hw().ibrd = ibrd;
      hw().fbrd = fbrd;

      return calc_baudrate_(clock_freq, ibrd, fbrd);
   }

   /**
    * @brief The baud rate produced by the dividers: clk / (16 * (ibrd + fbrd / 64)).
    */
   [[nodiscard]] static constexpr auto
   calc_baudrate_(std::uint32_t clock_freq, std::uint32_t ibrd, std::uint32_t fbrd) noexcept
      -> std::uint32_t
   {
      return static_cast<std::uint32_t>(
         (std::uint64_t{4} * clock_freq) / (std::uint64_t{64} * ibrd + fbrd));
   }

   /**
    * @brief Calculates the dividers closest to the requested baud rate.
    *
    * Rates too fast for the dividers give the fastest rate, and rates too slow give the slowest.
    *
    * @return A pair of dividers [ibrd, fbrd].
    */
   [[nodiscard]] static constexpr auto
   calc_baudrate_dividers_(std::uint32_t baudrate, std::uint32_t clock_freq) noexcept
      -> std::pair<std::uint32_t, std::uint32_t>
   {
      assert(baudrate > 0);
      assert(
         baudrate >= clock_freq / (16 * (IBRD_MAX + 1)) && baudrate <= clock_freq / 16);

      // The divisor is clk / (16 * baud) in 1/64 steps. Work in 1/128 steps so the rounding to
      // the nearest 1/64 is one add and one shift.
      const auto divisor_128 =
         static_cast<std::uint32_t>((std::uint64_t{8} * clock_freq) / baudrate);
      // Rounding can carry into IBRD (fbrd 64 is ibrd + 1); FBRD has no room for 64.
      const auto divisor_64 = (divisor_128 + 1) / 2;
      const auto ibrd = divisor_64 >> 6;
      const auto fbrd = divisor_64 & FBRD_MAX;

      if (ibrd < IBRD_MIN)
      {
         return {IBRD_MIN, 0};
      }
      if (ibrd > IBRD_MAX)
      {
         return {IBRD_MAX, FBRD_MAX};
      }
      return {ibrd, fbrd};
   }
};

/// Aliases for each Uart instance.
using Uart0 = Uart<0>;
using Uart1 = Uart<1>;

} // namespace ptl
