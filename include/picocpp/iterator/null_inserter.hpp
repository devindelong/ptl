/**
 * @copyright Copyright (c) 2026, Devin DeLong. All rights reserved.
 *
 * @license This code is distributed under the BSD 3-Clause License.
 *          See the LICENSE file for the full text of the license.
 *
 * @author Devin DeLong
 */

#pragma once

#include <iterator>

namespace picocpp
{

struct null_output_iterator
{
   using iterator_category = std::output_iterator_tag;
   using value_type = void;
   using difference_type = std::ptrdiff_t;
   using pointer = void;
   using reference = void;

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator*() noexcept -> null_output_iterator& { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator++() noexcept -> null_output_iterator& { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator++(int) noexcept -> null_output_iterator { return *this; }

   /**
    * @brief No-op.
    * @return *this
    */
   constexpr auto operator=(auto&&) noexcept -> null_output_iterator& { return *this; }
};

inline constinit auto null_inserter = null_output_iterator{};
} // namespace picocpp
