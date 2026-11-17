// ws2812.hpp — the on-board RGB LED of the SparkFun Thing Plus RP2350.
//
// The board has no plain GPIO user LED: the blue STAT LED hangs off the RM2
// module's GPIO0 (so it needs the cyw43 stack), and the only directly driveable
// indicator is a single WS2812 whose DATA IN is on RP2350 GPIO14 —
// PICO_DEFAULT_WS2812_PIN in the board header.
//
// The PIO program lives in pio/ws2812.pio; the ptl library generates
// ws2812.pio.h from it and links hardware_pio, so linking ptl is all that is
// needed.

#pragma once

#include "ws2812.pio.h"

#include <hardware/pio.h>
#include <pico/time.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>
#include <utility>

namespace ptl::devices::pio
{

enum class PioError
{
   no_free_sm,
   program_too_large,
   program_load_failed,
   fifo_timeout,
   invalid_config,
};

// ---------------------------------------------------------------------
// Program: wraps a loaded PIO program's location in instruction memory
// ---------------------------------------------------------------------

class PioProgram
{
 public:
   /**
    * @brief Loads a program inot a PIO.
    * @param pio A pointer to the PIO hardware instance (pio0, pio1, pio2).
    * @param program The PIO program to load.
    */
   [[nodiscard]] static auto load(pio_hw_t* pio, const pio_program_t& program) noexcept
      -> std::expected<PioProgram, PioError>
   {
      if (not pio_can_add_program(pio, &program))
      {
         return std::unexpected(PioError::program_too_large);
      }

      auto offset = pio_add_program(pio, &program);
      if (offset < 0)
      {
         return std::unexpected(PioError::program_load_failed);
      }

      return PioProgram{pio, &program, static_cast<std::uint32_t>(offset)};
   }

   // Deleted copy constructors.
   PioProgram(const PioProgram&) = delete;
   PioProgram& operator=(const PioProgram&) = delete;

   PioProgram(PioProgram&& other) noexcept
       : pio_{std::exchange(other.pio_, nullptr)}, program_{std::exchange(other.program_, nullptr)},
         offset_{other.offset_}
   {
   }

   PioProgram& operator=(PioProgram&& other) noexcept
   {
      if (this != &other)
      {
         unload();
         pio_ = std::exchange(other.pio_, nullptr);
         program_ = std::exchange(other.program_, nullptr);
         offset_ = other.offset_;
      }
      return *this;
   }

   ~PioProgram() { unload(); }

   /**
    * @brief Gets the instruction memory offset the program is loaded at.
    * @return The instruction memory offset.
    */
   [[nodiscard]] auto offset() const noexcept -> std::uint32_t { return offset_; }

   /**
    * @brief Gets the PIO hardware instance.
    * @return A pointer to the PIO hardware instance.
    */
   [[nodiscard]] auto pio() const noexcept -> pio_hw_t* { return pio_; }

 private:
   PioProgram(pio_hw_t* pio, const pio_program_t* program, std::uint32_t offset)
       : pio_{pio}, program_{program}, offset_{offset}
   {
   }

   auto unload() noexcept -> void
   {
      if (pio_ != nullptr and program_ != nullptr)
      {
         pio_remove_program(pio_, program_, offset_);
      }
   }

   pio_hw_t* pio_{nullptr};
   const pio_program_t* program_{nullptr};
   std::uint32_t offset_;
};

struct RgbwPixel
{
   std::uint8_t red{0};
   std::uint8_t green{0};
   std::uint8_t blue{0};
   std::uint8_t white{0};

   [[nodiscard]] static constexpr auto to_int(RgbwPixel const& color) noexcept
   {
      // clang-format off
      return static_cast<std::uint32_t>(color.green << 24) |
             static_cast<std::uint32_t>(color.red   << 16) |
             static_cast<std::uint32_t>(color.blue  << 8)  |
             static_cast<std::uint32_t>(color.white);
      // clang-format on
   }
};

class Ws2812
{
   static constexpr auto frequency = 800'000.0f;

 public:
   Ws2812(PIO pio, std::uint32_t sm, std::uint32_t pin_number) noexcept
       : pio_{pio}, sm_{sm}, pin_number_{pin_number}
   {
      // Gets the offset into program memory.
      offset_ = pio_add_program(pio, &ws2812_program);
      // Configure the PIO state machine.
      ws2812_program_init(pio, sm, offset_, pin_number, frequency, /*rgbw=*/false);
   }

   // Explicitly delete copy/move constructors.
   Ws2812(const Ws2812&) = delete;
   Ws2812& operator=(const Ws2812&) = delete;
   Ws2812(const Ws2812&&) = delete;
   Ws2812& operator=(const Ws2812&&) = delete;

   static auto latch() noexcept -> void { sleep_us(300); }

   auto write(RgbwPixel const& color) const noexcept -> void
   {
      pio_sm_put_blocking(pio_, sm_, RgbwPixel::to_int(color));
   }

   ~Ws2812()
   {
      // Stop executing.
      pio_sm_set_enabled(pio_, sm_, false);
      // Discard anything queued; or pio_sm_drain_tx_fifo to let it flush.
      pio_sm_clear_fifos(pio_, sm_);
      // Free the instruction memory.
      pio_remove_program(pio_, &ws2812_program, offset_);
   }

   // [[nodiscard]] static create(std::uint32_t pin) noexcept
   // {
   //    PIO pio{};
   //    std::uint32_t sm{};
   //    std::uint32_t offset{};
   //    // Picks any free SM across PIO0/1/2 and sets the block's GPIO base for
   //    // the pin. On the RP2350A here every GPIO is under 32, so the base is
   //    // always 0 — the call matters on RP2350B parts with pins above 31.
   //    const bool claimed = pio_claim_free_sm_and_add_program_for_gpio_range(
   //       &ws2812_program, &pio, &sm, &offset, pin, 1, true);
   //    if (not claimed)
   //    {
   //       return false;
   //    }
   //
   //    ws2812_program_init(pio, sm, offset, pin, 800'000.0f, /*rgbw=*/false);
   //    return Ws2812{pio, sm, offset};
   // }

 private:
   // void release() noexcept
   // {
   //    if (owned_)
   //    {
   //
   //       pio_remove_program_and_unclaim_sm(&ws2812_program, pio_, sm_, offset_);
   //       owned_ = false;
   //    }
   // }

   PIO pio_{};
   std::uint32_t sm_{};
   std::uint32_t pin_number_{};
   std::uint32_t offset_;
};

} // namespace ptl::devices::pio

// Usage:
//
//   auto led = dd::Ws2812::create();
//   if (not led) return -1;
//   led->show(dd::RgbPixel{.red = 255}.scaled(16));
