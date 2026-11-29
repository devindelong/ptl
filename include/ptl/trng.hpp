/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */
#pragma once

#if !PICO_RP2350
#   error "ptl/trng.hpp: the TRNG is only available on RP2350"
#endif

#include "ptl/chrono.hpp"
#include "ptl/register/atomic.hpp"
#include "ptl/resets/resets.hpp"

#include <hardware/regs/intctrl.h>
#include <hardware/structs/trng.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <type_traits>
#include <utility>

namespace ptl
{

/**
 * @brief Why a TRNG read failed.
 */
enum class TrngError : std::uint8_t
{
   timeout,         ///< The deadline passed before a result was ready
   autocorrelation, ///< The autocorrelation test failed four times in a row; the TRNG was reset
};

/**
 * @brief The TRNG's interrupt sources. Combine them with |.
 *
 * All of them are ORed into the TRNG's one interrupt line (Trng::irq). The values are the bits of
 * RNG_IMR, RNG_ISR and RNG_ICR.
 */
enum class TrngInterrupt : std::uint8_t
{
   none = 0,                                         ///< No sources
   block_ready = TRNG_RNG_ISR_EHR_VALID_BITS,        ///< A block is ready for take_block()
   autocorrelation = TRNG_RNG_ISR_AUTOCORR_ERR_BITS, ///< Failed 4 times in a row; needs reset()
   repetition = TRNG_RNG_ISR_CRNGT_ERR_BITS,         ///< Two consecutive 16-bit blocks matched
   von_neumann = TRNG_RNG_ISR_VN_ERR_BITS,           ///< 32 consecutive equal bits were collected
   errors = autocorrelation | repetition | von_neumann, ///< Every health test failure
   all = block_ready | errors,                          ///< Every source
};

[[nodiscard]] constexpr auto operator|(TrngInterrupt lhs, TrngInterrupt rhs) noexcept
   -> TrngInterrupt
{
   return static_cast<TrngInterrupt>(std::to_underlying(lhs) | std::to_underlying(rhs));
}

[[nodiscard]] constexpr auto operator&(TrngInterrupt lhs, TrngInterrupt rhs) noexcept
   -> TrngInterrupt
{
   return static_cast<TrngInterrupt>(std::to_underlying(lhs) & std::to_underlying(rhs));
}

/**
 * @brief The result of a TRNG read.
 */
template <typename T>
using TrngExpected = std::expected<T, TrngError>;

/**
 * @brief Settings for the TRNG's ring oscillator and sampling.
 *
 * The RP2350 datasheet (section 12.12.2) suggests a chain length of 0 or 1 and a sample count of
 * 20-25. On hardware those settings are not good enough, so the defaults come from a measured
 * sweep of every chain length instead. For each setting, 100 blocks were read with read_for() and
 * a 500 ms timeout, on one RP2350 board (Pimoroni Pico Plus 2 W):
 *
 * | chain | samples |  ok | autoc | tout | mean us |  ones | lag-1  | lag-2  | lag-3  |
 * |------:|--------:|----:|------:|-----:|--------:|------:|-------:|-------:|-------:|
 * |     0 |      25 |  13 |    87 |    0 |     190 | 0.514 | +0.127 | -0.068 | -0.105 |
 * |     0 |      50 |  97 |     3 |    0 |   10410 | 0.502 | -0.227 | +0.040 | -0.006 |
 * |     0 |     100 |  97 |     3 |    0 |     958 | 0.498 | -0.170 | +0.068 | -0.021 |
 * |     0 |     200 | 100 |     0 |    0 |    1065 | 0.502 | +0.021 | +0.009 | +0.010 |
 * |     0 |     400 | 100 |     0 |    0 |    2248 | 0.501 | -0.007 | -0.006 | -0.002 |
 * |     0 |     800 | 100 |     0 |    0 |    4445 | 0.501 | -0.006 | -0.011 | +0.001 |
 * |     0 |    1600 | 100 |     0 |    0 |    8968 | 0.498 | -0.007 | -0.007 | +0.013 |
 * |     1 |      25 |  25 |    75 |    0 |    1048 | 0.506 | -0.256 | +0.068 | +0.000 |
 * |     1 |      50 |  99 |     1 |    0 |     262 | 0.501 | -0.060 | -0.014 | -0.070 |
 * |     1 |     100 | 100 |     0 |    0 |     538 | 0.499 | -0.104 | +0.058 | -0.025 |
 * |     1 |     200 | 100 |     0 |    0 |    1216 | 0.500 | -0.058 | +0.035 | -0.006 |
 * |     1 |     400 | 100 |     0 |    0 |    2312 | 0.496 | -0.009 | -0.009 | +0.000 |
 * |     1 |     800 | 100 |     0 |    0 |    4554 | 0.498 | +0.007 | -0.001 | -0.002 |
 * |     1 |    1600 | 100 |     0 |    0 |    8991 | 0.503 | -0.000 | +0.009 | +0.007 |
 * |     2 |      25 |  94 |     6 |    0 |     333 | 0.500 | -0.194 | +0.065 | -0.038 |
 * |     2 |      50 |   0 |   100 |    0 |       - |     - |      - |      - |      - |
 * |     2 |     100 |  98 |     2 |    0 |     436 | 0.501 | +0.089 | +0.050 | -0.010 |
 * |     2 |     200 | 100 |     0 |    0 |    1486 | 0.500 | -0.123 | +0.030 | -0.007 |
 * |     2 |     400 | 100 |     0 |    0 |    2238 | 0.496 | -0.003 | -0.002 | -0.020 |
 * |     2 |     800 | 100 |     0 |    0 |    4523 | 0.501 | +0.003 | -0.003 | +0.003 |
 * |     2 |    1600 | 100 |     0 |    0 |    8857 | 0.504 | +0.005 | +0.002 | -0.003 |
 * |     3 |      25 |   0 |   100 |    0 |       - |     - |      - |      - |      - |
 * |     3 |      50 |   0 |   100 |    0 |       - |     - |      - |      - |      - |
 * |     3 |     100 |  72 |    28 |    0 |    3138 | 0.502 | -0.232 | +0.039 | +0.007 |
 * |     3 |     200 | 100 |     0 |    0 |    1307 | 0.497 | -0.104 | +0.030 | -0.008 |
 * |     3 |     400 | 100 |     0 |    0 |    2175 | 0.493 | +0.019 | +0.007 | +0.007 |
 * |     3 |     800 | 100 |     0 |    0 |    4421 | 0.503 | +0.003 | -0.005 | -0.011 |
 * |     3 |    1600 | 100 |     0 |    0 |    8948 | 0.503 | +0.009 | -0.002 | -0.004 |
 *
 * Columns:
 * - chain: chain_length, the ring oscillator's inverter-chain length.
 * - samples: sample_count, the clock cycles between two samples of the ring oscillator.
 * - ok: reads, out of 100, that returned a block.
 * - autoc: reads that returned TrngError::autocorrelation, so the TRNG was reset.
 * - tout: reads that returned TrngError::timeout.
 * - mean us: the average time of the reads that returned a block, in microseconds. It includes
 *   blocks that failed the von Neumann or CRNGT test and were generated again inside the read.
 *   A dash means no read returned a block, so this and the following columns have no data.
 * - ones: the fraction of one bits across all the blocks returned. Independent, unbiased bits
 *   give 0.500; for about 19,000 bits, one standard deviation of chance is about 0.004.
 * - lag-1, lag-2, lag-3: the correlation between bits 1, 2 or 3 places apart within a block, with
 *   bits counted as +1 and -1 and averaged over every such pair. Independent bits give 0; values
 *   near +1 mean bits tend to repeat and values near -1 mean they tend to alternate. For about
 *   19,000 pairs, one standard deviation of chance is about 0.007, so values beyond about
 *   +/-0.015 mean the bits are correlated.
 *
 * A setting is good when autoc is 0 and every lag is within +/-0.015. Chain lengths 0 and 1 first
 * meet both at a sample count of 400; chain lengths 2 and 3 only at 800, with one lag just outside
 * the band at 400. Longer chains are also worse at low sample counts: chain length 2 at 50, and 3
 * at 25 and 50, failed the autocorrelation test on every read. The time per block depends on the
 * sample count, not the chain length, so a longer chain gains nothing.
 *
 * The default, chain length 1 with a sample count of 400, takes about 2.3 ms per block and measured
 * clean in all three sweeps run. Up to a sample count of 200 the health tests pass most or all
 * blocks at every chain length, but the bits are still correlated, so a lack of autoc failures
 * alone does not mean the output is good. Results at low sample counts also vary from run to run,
 * and a few very slow blocks can dominate the mean, as at chain length 0, sample count 50.
 *
 * The ring oscillator's speed varies between chips and with temperature, so repeat the
 * measurement before relying on these defaults somewhere they have not been checked.
 */
struct TrngConfig
{
   /// The longest chain_length; the ring oscillator has four inverter-chain lengths.
   static constexpr auto max_chain_length = std::uint8_t{3};

   /// The ring oscillator's inverter-chain length, from 0 to max_chain_length. Larger values are
   /// longer chains, so the oscillator runs slower.
   std::uint8_t chain_length{1};

   /// Clock cycles between two samples of the ring oscillator.
   std::uint32_t sample_count{400};
};

/**
 * @brief Interface to the RP2350 true random number generator (TRNG).
 *
 * All members are static. Each read returns a block of 192 random bits, gathered from the jitter of
 * a free-running ring oscillator and checked by the TRNG's built-in health tests:
 *
 * @code
 * ptl::Trng::init();
 *
 * if (auto block = ptl::Trng::read_for(std::chrono::milliseconds{50}))
 * {
 *    seed_my_prng((*block)[0], (*block)[1]);
 * }
 * @endcode
 *
 * Generation takes about 2.3 ms on average with the default settings, but an occasional block takes
 * more than 100 times as long, and a block that fails a health test is thrown away and generated
 * again (RP2350 datasheet section 12.12.4). The TRNG suits seeds, keys and nonces; to make large
 * amounts of random data, seed a software generator with it.
 *
 * By default only Secure, Privileged code can access the TRNG (ACCESSCTRL TRNG register).
 */
class Trng
{
   using Clock = chrono::AbsoluteClock;
   using Reset = Resets<ResetBlock::trng>;

   // The RNG_ISR and RNG_ICR bits for the health tests that fail a single run. The next run starts
   // fresh once they are cleared.
   static constexpr auto retry_errors_ = TRNG_RNG_ISR_VN_ERR_BITS | TRNG_RNG_ISR_CRNGT_ERR_BITS;

   // Every RNG_ISR bit that ends a run.
   static constexpr auto run_done_ =
      TRNG_RNG_ISR_EHR_VALID_BITS | retry_errors_ | TRNG_RNG_ISR_AUTOCORR_ERR_BITS;

public:
   /// The TRNG's interrupt line, for ptl::Irq. Every interrupt source raises it.
   static constexpr auto irq = static_cast<std::uint32_t>(TRNG_IRQ);

   /// The number of 32-bit words in a block.
   static constexpr auto block_words = std::extent_v<decltype(trng_hw_t::ehr_data)>;

   /// One block of random bits: 192 bits in six 32-bit words.
   using Block = std::array<std::uint32_t, block_words>;

   // ------------------------------------------------------------------------------------
   // Initialization
   // ------------------------------------------------------------------------------------

   /**
    * @brief Resets the TRNG and configures it.
    * @param config The ring oscillator and sampling settings.
    */
   static auto init(TrngConfig const& config = {}) noexcept -> void
   {
      config_ = config;
      Reset::restart();
      configure_();
   }

   /**
    * @brief Holds the TRNG in reset.
    */
   static auto deinit() noexcept -> void { Reset::hold(); }

   /**
    * @brief Resets the TRNG, keeping the init() settings and the enabled interrupts.
    *
    * The only way to recover from the autocorrelation failure. A plain reset would also mask
    * every interrupt source again, so this puts the enables back.
    */
   static auto reset() noexcept -> void
   {
      const auto mask = static_cast<std::uint32_t>(trng_hw->rng_imr);
      Reset::restart();
      configure_();
      trng_hw->rng_imr = mask;
   }

   // ------------------------------------------------------------------------------------
   // Read
   // ------------------------------------------------------------------------------------

   /**
    * @brief Reads one block of random bits, giving up at a deadline.
    *
    * Blocks that fail the von Neumann or CRNGT test are thrown away and generated again. If the
    * autocorrelation test fails, the TRNG stops working until it is reset, so this resets it and
    * returns TrngError::autocorrelation; the next read can try again.
    *
    * @param deadline When to give up.
    * @return The block, or the error.
    */
   [[nodiscard]] static auto read_until(Clock::time_point deadline) noexcept -> TrngExpected<Block>
   {
      auto status = run_(deadline);

      // A run that only failed the von Neumann or CRNGT test is thrown away; start another.
      while (failed_retryable_(status))
      {
         stop_();
         status = run_(deadline);
      }

      if (status == 0)
      {
         stop_();
         return std::unexpected(TrngError::timeout);
      }

      if (status & TRNG_RNG_ISR_AUTOCORR_ERR_BITS)
      {
         // Only a reset clears this error.
         reset();
         return std::unexpected(TrngError::autocorrelation);
      }

      // The run finished a block.
      return take_block();
   }

   /**
    * @brief Reads one block of random bits, giving up after a timeout.
    *
    * See read_until().
    */
   [[nodiscard]] static auto read_for(Clock::duration timeout) noexcept -> TrngExpected<Block>
   {
      return read_until(Clock::now() + timeout);
   }

   /**
    * @brief Reads one block of random bits, waiting as long as it takes.
    *
    * See read_until(). Only fails with TrngError::autocorrelation.
    */
   [[nodiscard]] static auto read() noexcept -> TrngExpected<Block>
   {
      return read_until(Clock::time_point::max());
   }

   // ------------------------------------------------------------------------------------
   // Interrupts
   //
   // All the sources are ORed into the TRNG's interrupt line, Trng::irq. Install a handler on
   // that line with ptl::Irq, then enable the sources here. Every source is off at reset.
   //
   // To make blocks from the handler: start() a run, and when the handler sees block_ready,
   // take_block() and start() the next one. If it sees repetition or von_neumann, the run is
   // thrown away: start() again, which also clears them. If it sees autocorrelation, the TRNG has
   // stopped until reset(); then start() again.
   //
   // read_until() and the other reads poll the same flags and clear them themselves, so do not
   // run one while a handler is driving the TRNG.
   // ------------------------------------------------------------------------------------

   /**
    * @brief Lets interrupt sources raise the TRNG's interrupt line. Off at reset.
    *
    * In RNG_IMR a set bit masks a source, the opposite of the other blocks; this takes care of
    * that. The RNG_IMR register description (RP2350 datasheet 12.12) says so too, but the
    * section's usage text says to set bits to generate interrupts. The register description is
    * the right one: interrupts only arrive with the bits cleared.
    *
    * @param sources The sources to enable. Others keep their state.
    */
   static auto enable_interrupts(TrngInterrupt sources) noexcept -> void
   {
      atomic_register_clear(trng_hw->rng_imr, std::to_underlying(sources));
   }

   /**
    * @brief Stops interrupt sources from raising the TRNG's interrupt line.
    * @param sources The sources to disable. Others keep their state.
    */
   static auto disable_interrupts(TrngInterrupt sources) noexcept -> void
   {
      atomic_register_set(trng_hw->rng_imr, std::to_underlying(sources));
   }

   /**
    * @brief Gets the enabled interrupt sources.
    * @return The sources not masked in RNG_IMR.
    */
   [[nodiscard]] static auto enabled_interrupts() noexcept -> TrngInterrupt
   {
      return static_cast<TrngInterrupt>(~trng_hw->rng_imr & std::to_underlying(TrngInterrupt::all));
   }

   /**
    * @brief Gets the enabled sources that are raised now, which are what is raising the line.
    * @return The sources set in RNG_ISR and not masked in RNG_IMR.
    */
   [[nodiscard]] static auto pending_interrupts() noexcept -> TrngInterrupt
   {
      return static_cast<TrngInterrupt>(
         trng_hw->rng_isr & ~trng_hw->rng_imr & std::to_underlying(TrngInterrupt::all));
   }

   /**
    * @brief Clears interrupt sources.
    *
    * autocorrelation cannot be cleared this way, so it is ignored: only reset() clears it.
    * start() and take_block() also clear the others.
    *
    * @param sources The sources to clear.
    */
   static auto clear_interrupts(TrngInterrupt sources) noexcept -> void
   {
      constexpr auto clearable =
         TrngInterrupt::block_ready | TrngInterrupt::repetition | TrngInterrupt::von_neumann;
      trng_hw->rng_icr = std::to_underlying(sources & clearable);
   }

   /**
    * @brief Starts collecting a block. block_ready (or a health test error) is raised when the
    * run ends.
    *
    * Throws away any run in progress and clears the clearable sources first.
    */
   static auto start() noexcept -> void
   {
      stop_();
      trng_hw->rnd_source_enable = TRNG_RND_SOURCE_ENABLE_RND_SRC_EN_BITS;
   }

   /**
    * @brief Takes the finished block and stops the source. Call it once block_ready is raised.
    * @return The block.
    */
   [[nodiscard]] static auto take_block() noexcept -> Block
   {
      // Reading EHR_DATA[5] clears all the result registers, so it has to be read last;
      // ranges::copy reads from the first element to the last, one volatile read each.
      auto block = Block{};
      std::ranges::copy(trng_hw->ehr_data, block.begin());
      stop_();
      return block;
   }

private:
   // Runs the source until it finishes a block or fails a health test. Returns the RNG_ISR bits
   // that ended the run, or 0 if the deadline passed first.
   [[nodiscard]] static auto run_(Clock::time_point deadline) noexcept -> std::uint32_t
   {
      trng_hw->rnd_source_enable = TRNG_RND_SOURCE_ENABLE_RND_SRC_EN_BITS;

      auto status = trng_hw->rng_isr;
      while (not(status & run_done_))
      {
         if (Clock::now() >= deadline)
         {
            return 0;
         }
         status = trng_hw->rng_isr;
      }
      return status;
   }

   // Checks whether a run failed only a health test that a new run can recover from: not the
   // autocorrelation test, which needs a reset, and not alongside a finished block.
   [[nodiscard]] static constexpr auto failed_retryable_(std::uint32_t status) noexcept -> bool
   {
      constexpr auto final_bits = TRNG_RNG_ISR_AUTOCORR_ERR_BITS | TRNG_RNG_ISR_EHR_VALID_BITS;
      return (status & retry_errors_) and not(status & final_bits);
   }

   // Writes the settings. Changing them while the source is enabled is not supported, so the
   // source is stopped first.
   static auto configure_() noexcept -> void
   {
      stop_();
      trng_hw->trng_config = std::min(config_.chain_length, TrngConfig::max_chain_length);
      trng_hw->sample_cnt1 = config_.sample_count;
   }

   // Stops the source and discards any partly collected bits and finished-run flags, so the next
   // run starts from nothing. RST_BITS_COUNTER only takes effect while the source is disabled.
   static auto stop_() noexcept -> void
   {
      // Every RNG_ICR bit software can clear. AUTOCORR_ERR is not one of them; only a reset clears
      // it. EHR_VALID is included so a block that finished just as a read timed out is not seen
      // by the next run.
      constexpr auto clearable =
         TRNG_RNG_ICR_EHR_VALID_BITS | TRNG_RNG_ICR_VN_ERR_BITS | TRNG_RNG_ICR_CRNGT_ERR_BITS;

      // RND_SRC_EN is the register's only field, so a plain write is enough.
      trng_hw->rnd_source_enable = 0;
      trng_hw->rng_icr = clearable;
      trng_hw->rst_bits_counter = TRNG_RST_BITS_COUNTER_RST_BITS_COUNTER_BITS;
   }

   // The settings given to init(), kept so they can be written again after a reset.
   inline static auto config_ = TrngConfig{};
};

} // namespace ptl
