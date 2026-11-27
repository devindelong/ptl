/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

// The accelerator is a memory-mapped peripheral of the RP2350, usable from both its Arm and its
// RISC-V cores, not an extension of the Cortex-M33. No Arm feature macro describes it
// (__ARM_FEATURE_SHA2 is the Armv8-A crypto extension, which the M33 does not have), so this
// checks the chip's address map for the block instead.
#include <hardware/regs/addressmap.h>

#ifndef SHA256_BASE
#   error "ptl/sha256.hpp: the SHA-256 accelerator is only available on RP2350"
#endif

#include "ptl/bit.hpp"
#include "ptl/endian.hpp"
#include "ptl/functional.hpp"
#include "ptl/register/address.hpp"
#include "ptl/resets/resets.hpp"

#include <hardware/structs/sha256.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <ranges>
#include <span>
#include <type_traits>

namespace ptl
{

/**
 * @brief Why a SHA-256 calculation failed.
 */
enum class Sha256Error : std::uint8_t
{
   /// Data was written while the accelerator was busy, so it was dropped and the digest is wrong.
   /// Only happens if something else, such as a DMA channel or a bootrom call, used the
   /// accelerator during the calculation.
   data_lost,
};

/**
 * @brief A 1-byte value that can be hashed as raw message bytes, such as std::byte, char or
 * std::uint8_t.
 *
 * bool is excluded: it is 1 byte, but holds a truth value rather than message data.
 */
template <typename T>
concept sha256_byte = (sizeof(T) == 1) && std::is_trivially_copyable_v<T> &&
                      not std::same_as<std::remove_cv_t<T>, bool>;

/**
 * @brief A contiguous range of sha256_byte values, such as a std::array of bytes or a
 * string_view.
 */
template <typename R>
concept sha256_byte_range = std::ranges::contiguous_range<R> && std::ranges::sized_range<R> &&
                            sha256_byte<std::ranges::range_value_t<R>>;

/**
 * @brief A SHA-256 calculation on the RP2350's SHA-256 accelerator (FIPS 180-4).
 *
 * Feed the message in with update(), in as many pieces as you like, then call finish() for the
 * digest. The accelerator does the hashing; this class adds the padding and the length that
 * SHA-256 needs at the end, and handles messages of any length and alignment. For a message
 * that is already in one piece, hash() does all three steps.
 *
 * @code
 * ptl::Sha256::init();
 *
 * if (auto digest = ptl::Sha256::hash(std::string_view{"abc"}))
 * {
 *    // digest->front() == 0xba
 * }
 * @endcode
 *
 * There is one accelerator, so only one calculation can be in progress at a time. Starting a
 * second Sha256 while another is still being fed corrupts both. Bootrom functions that use the
 * accelerator (for example, image signature checks) take the bootrom's SHA-256 lock first; take
 * that lock yourself if you call them while a calculation is in progress.
 *
 * The accelerator is only ever given whole 64-byte blocks, as 16 word writes. Whole blocks of the
 * message go straight from the caller's memory; a part-block left over at the end of an update()
 * waits in a 64-byte buffer inside the object until later data or finish() completes it. At
 * 150 MHz, hashing from the CPU runs at tens of MB/s.
 */
class Sha256
{
   using Reset = Resets<ResetBlock::sha256>;

   /// The size of a digest, in bytes.
   static constexpr auto digest_size = std::size_t{32};

   /// The size of the message blocks the accelerator digests, in bytes.
   static constexpr auto block_size = std::size_t{64};

   /// The size of the words the accelerator takes in and gives out (WDATA and SUM), in bytes.
   static constexpr auto word_size = sizeof(std::uint32_t);

   /// The number of SUM words in a digest.
   static constexpr auto words_per_digest = digest_size / word_size;

   /// The number of WDATA word writes in a block.
   static constexpr auto words_per_block = block_size / word_size;

public:
   /// A SHA-256 digest, in the standard byte order (the order sha256sum prints).
   using Digest = std::array<std::uint8_t, digest_size>;

   /**
    * @brief A type that holds a value on success or a Sha256Error on failure.
    */
   template <typename T>
   using Expected = std::expected<T, Sha256Error>;

   /**
    * @brief Resets the accelerator and takes it out of reset.
    *
    * Call once at startup, before the first calculation: the accelerator is not guaranteed to be
    * out of reset at boot. Any calculation in progress is lost.
    */
   static auto init() noexcept -> void { Reset::restart(); }

   /**
    * @brief Holds the accelerator in reset, which stops it and saves power.
    *
    * Any calculation in progress is lost. Call init() before using it again.
    */
   static auto deinit() noexcept -> void { Reset::hold(); }

   /**
    * @brief Hashes a whole message in one call.
    *
    * The same as constructing a Sha256, calling update() once and then finish(). Use those
    * instead when the message arrives in pieces.
    *
    * @tparam R A contiguous range of 1-byte values; see sha256_byte_range.
    * @param message The message. May be empty.
    * @return The digest, or Sha256Error::data_lost.
    */
   template <sha256_byte_range R>
   [[nodiscard]] static auto hash(R&& message) noexcept -> Expected<Digest>
   {
      auto sha = Sha256{};
      sha.update(message);
      return sha.finish();
   }

   /**
    * @brief Starts a new calculation, the same as start().
    *
    * Resets the accelerator's state for a new message, so it also cancels any calculation that
    * another Sha256 object has in progress.
    */
   [[nodiscard]] Sha256() noexcept { start(); }

   // Not copyable.
   Sha256(Sha256 const&) = delete;
   auto operator=(Sha256 const&) -> Sha256& = delete;

   /**
    * @brief Throws away the message so far and starts a new calculation.
    *
    * Sets CSR.START, which loads the SHA-256 initial hash values into the accelerator and clears
    * its counters, and clears the ERR_WDATA_NOT_RDY flag so finish() only reports errors from
    * this calculation. Call this to reuse the object after finish().
    */
   auto start() noexcept -> void
   {
      // The reset value keeps BSWAP on (bytes go in first-byte-most-significant, as SHA-256
      // expects) and DMA_SIZE at 32-bit. Writing ERR_WDATA_NOT_RDY clears it.
      hw().csr = SHA256_CSR_RESET | SHA256_CSR_ERR_WDATA_NOT_RDY_BITS | SHA256_CSR_START_BITS;
      byte_length_ = 0;
   }

   /**
    * @brief Adds the next part of the message.
    *
    * Call as many times as needed, with pieces of any size and alignment; the digest is the
    * same as for the whole message in one call. Waits whenever the accelerator is busy
    * digesting a block.
    *
    * The data goes in three steps:
    *
    * 1. If an earlier update() left a part-block in the buffer, top it up, and send it once it
    *    is full.
    * 2. Send whole blocks straight from @p data, with no copy.
    * 3. Copy what is left, less than a block, into the buffer for the next update() or
    *    finish().
    *
    * @tparam R A contiguous range of 1-byte values; see sha256_byte_range.
    * @param data The next bytes of the message. May be empty.
    */
   template <sha256_byte_range R>
   auto update(R&& data) noexcept -> void
   {
      // The part of the message not dealt with yet. Its type is spelled out, rather than auto,
      // so it does not depend on R and first<N>() needs no 'template' keyword.
      auto rest = std::span<const std::byte>{
         std::as_bytes(std::span{std::ranges::data(data), std::ranges::size(data)})};

      // Step 1: top up a part-block that an earlier update() left in the buffer.
      rest = top_up_buffer_(rest);

      // Step 2: whole blocks. The loop condition makes first<block_size>() safe.
      while (rest.size() >= block_size)
      {
         write_block_(rest.first<block_size>());
         byte_length_ += block_size;
         rest = rest.subspan(block_size);
      }

      // Step 3: keep the start of the next block. rest is shorter than a block, so it fits. If
      // it is not empty, step 1 sent the buffer or found it empty, so the copy starts at 0.
      std::ranges::copy(rest, buffer_.begin());
      byte_length_ += rest.size();
   }

   /**
    * @brief Ends the message and gets its digest.
    *
    * Sends the last block or two with the padding (see write_padding_()), waits for
    * CSR.SUM_VLD, which shows the last
    * block has been digested, and reads the words_per_digest SUM registers. Each holds 4 digest
    * bytes, most significant first, so each word is converted to big-endian to give the
    * standard byte order.
    *
    * The object cannot take more data afterwards; call start() to begin a new calculation.
    *
    * @return The digest, or Sha256Error::data_lost if the accelerator reported a write while
    * it was busy, which means something else used it during this calculation.
    */
   [[nodiscard]] auto finish() noexcept -> Expected<Digest>
   {
      write_padding_();

      // Wait for the last block to be digested: SUM_VLD goes high once the SUM registers hold
      // the final hash.
      while (not(hw().csr & SHA256_CSR_SUM_VLD_BITS))
      {
      }

      // ERR_WDATA_NOT_RDY stays set if any write since start() arrived while the accelerator was
      // busy. That write was dropped, so the digest is wrong.
      if (hw().csr & SHA256_CSR_ERR_WDATA_NOT_RDY_BITS)
      {
         return std::unexpected{Sha256Error::data_lost};
      }

      // Each SUM word holds four digest bytes, most significant first. native_to_big() puts
      // them in that order in memory, so the words are the digest bytes in order.
      auto words = std::array<std::uint32_t, words_per_digest>{};
      for (auto&& [word, sum] : std::views::zip(words, hw().sum))
      {
         word = native_to_big(sum);
      }
      return std::bit_cast<Digest>(words);
   }

   /**
    * @brief Gets the length of the message so far.
    *
    * Counts every byte passed to update() since the calculation started, including any still
    * waiting in the buffer. The padding is never counted.
    *
    * @return The message length, in bytes.
    */
   [[nodiscard]] auto size() const noexcept -> std::uint64_t { return byte_length_; }

private:
   /**
    * @brief Gets a reference to the accelerator's registers.
    * @return The SHA256 register struct, at Sha256HardwareAddress_v<0>.
    */
   [[nodiscard]] static auto hw() noexcept -> sha256_hw_t&
   {
      return *reinterpret_cast<sha256_hw_t*>(Sha256HardwareAddress_v<0>);
   }

   /**
    * @brief Waits until the accelerator can take more data.
    *
    * After the 16th word of a block, CSR.WDATA_RDY goes low for 57 cycles while the block is
    * digested. A write during that time is dropped and sets ERR_WDATA_NOT_RDY, so this must be
    * called before the first write of every block.
    */
   static auto wait_ready_() noexcept -> void
   {
      while (not(hw().csr & SHA256_CSR_WDATA_RDY_BITS))
      {
      }
   }

   /**
    * @brief Tops up a part-block left in the buffer, and sends it once it is full.
    *
    * Copies as much of @p data as fits after the bytes already in the buffer. If that fills the
    * buffer, sends it as a block. Does nothing if the buffer is empty.
    *
    * @param data The next bytes of the message.
    * @return The part of @p data that was not used: all of it if the buffer was empty, and
    * nothing if the buffer is still not full.
    */
   auto top_up_buffer_(std::span<const std::byte> data) noexcept -> std::span<const std::byte>
   {
      const auto offset = block_offset_bytes_();
      if (offset == 0)
      {
         return data;
      }

      const auto count = std::min(data.size(), block_size - offset);
      std::ranges::copy(data.first(count), std::span{buffer_}.subspan(offset).begin());
      byte_length_ += count;

      if (block_offset_bytes_() == 0)
      {
         write_block_(buffer_);
      }
      return data.subspan(count);
   }

   /**
    * @brief Pads the part-block in the buffer and sends the last block or two (FIPS 180-4
    * section 5.1.1).
    *
    * The accelerator only digests whole 64-byte blocks and does not pad the message itself
    * (RP2350 datasheet section 12.13.1), so this does. The padding has three parts:
    *
    * 1. A single 1 bit straight after the message, written as the byte 0x80 (1000'0000). It
    *    marks where the message ends, so that, for example, "abc" and "abc\0" pad differently.
    * 2. 0 bits until exactly 8 bytes of the block are left. If fewer than 9 bytes were free
    *    after the message, the zeros fill this block and run on into a second block.
    * 3. The length of the original message in bits, not counting the padding, as a 64-bit
    *    big-endian number in those last 8 bytes. It makes messages of different lengths always
    *    pad differently, and is part of what makes SHA-256 secure.
    *
    * For the 3-byte message "abc" (24 bits), the padded message is one block:
    *
    * @code
    * offset:  0  1  2  3  4 ... 55   56 57 58 59 60 61 62 63
    * bytes:  61 62 63 80 00 ... 00   00 00 00 00 00 00 00 18
    *         "abc"    |   zeros  |   24 (0x18) as 64 bits, most significant byte first
    *                  1 bit
    * @endcode
    *
    * A 60-byte message leaves only 4 bytes in its block: 0x80 and 3 zeros finish it, then a
    * second block holds 56 zeros and the length (480 bits).
    *
    * The padding is built in the buffer, after the message bytes already there, so it goes to
    * the accelerator as whole blocks like everything else.
    */
   auto write_padding_() noexcept -> void
   {
      static constexpr auto length_size = sizeof(std::uint64_t);

      const auto length_in_bits = byte_length_ * 8;
      auto offset = block_offset_bytes_();

      // Part 1: the 1 bit, followed by seven 0 bits to fill out the byte. There is always room,
      // because a full block would already have been sent.
      buffer_[offset++] = std::byte{0x80};

      // No room left for the length: zero the rest of this block, send it, and start another.
      if (offset > block_size - length_size)
      {
         std::ranges::fill(std::span{buffer_}.subspan(offset), std::byte{0});
         write_block_(buffer_);
         offset = 0;
      }

      // Part 2: zeros until 8 bytes are left in the block.
      std::ranges::fill(std::span{buffer_}.subspan(offset, block_size - length_size - offset),
                        std::byte{0});

      // Part 3: the message length in bits, big-endian, in the last 8 bytes. RP2350 is
      // little-endian, so native_to_big() reverses the bytes, which are then stored in memory
      // order.
      to_bytes(native_to_big(length_in_bits), std::span{buffer_}.last<length_size>());
      write_block_(buffer_);
   }

   /**
    * @brief Gets how far into the current 64-byte block the message is, in bytes.
    *
    * This is also how many bytes are waiting in the buffer. block_size is a power of 2, so the
    * low bits of byte_length_ are the remainder of dividing by it: masking with block_size - 1
    * is the same as byte_length_ % block_size.
    *
    * @return The offset in bytes, in the range [0, block_size). 0 means the buffer is empty and
    * the next byte starts a new block.
    */
   [[nodiscard]] auto block_offset_bytes_() const noexcept -> std::size_t
   {
      static_assert(std::has_single_bit(block_size), "block_size must be a power of 2");
      return static_cast<std::size_t>(byte_length_ & (block_size - 1));
   }

   /**
    * @brief Sends one whole 64-byte block to the accelerator as words_per_block word writes.
    *
    * The only function that writes WDATA. Waits for the accelerator once, before the first
    * word; it then stays ready until the 16th word completes the block. Does not change
    * byte_length_; the callers count the message bytes themselves.
    *
    * Not inlined: it has several callers, and an inlined copy would run the same instructions
    * (the WDATA writes are volatile, and the data is only known at run time), so one shared
    * copy saves flash and XIP cache for the cost of a call per block.
    *
    * @param block The block's bytes, in message order. Need not be word-aligned.
    */
   [[gnu::noinline]] static auto write_block_(std::span<const std::byte, block_size> block) noexcept
      -> void
   {
      wait_ready_();

      auto rest = std::span<const std::byte>{block};
      ptl::repeat(
         [&]
         {
            // Byte order, for message bytes b0 b1 b2 b3 (b0 first in memory):
            //
            // 1. memcpy() loads them as the CPU stores them, little-endian: b0 is the least
            //    significant byte of the word.
            // 2. The accelerator's bus side also takes words little-endian.
            // 3. The SHA-256 core is big-endian: it needs b0 as the most significant byte.
            //    CSR.BSWAP, which start() leaves on, reverses each word between the bus side
            //    and the core to do that.
            //
            // So do not byte-swap the word here (for example with native_to_big()): BSWAP
            // already does, and swapping twice would put the bytes back in the wrong order.
            auto word = std::uint32_t{};
            std::memcpy(&word, rest.data(), sizeof(word));
            hw().wdata = word;
            rest = rest.subspan(word_size);
         },
         words_per_block);
   }

   /// The start of a block not yet sent to the accelerator. Only the first
   /// block_offset_bytes_() bytes are message data.
   std::array<std::byte, block_size> buffer_{};

   /// Message bytes passed to update() since start(), including those still in buffer_. Its
   /// value modulo block_size is how many bytes buffer_ holds.
   std::uint64_t byte_length_{0};
};

} // namespace ptl
