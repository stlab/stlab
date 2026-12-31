/*
    Copyright 2013 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/
/**************************************************************************************************/

#ifndef STLAB_ALGORITHM_REVERSE_HPP
#define STLAB_ALGORITHM_REVERSE_HPP

/*! @file reverse.hpp
 *  @brief Reverse algorithms for bidirectional iterator ranges.
 */

#include <algorithm>
#include <iterator>
#include <utility>

#include <stlab/algorithm/node_reverse.hpp>
#include <stlab/config.hpp>

namespace stlab {
STLAB_VERSION_NAMESPACE_BEGIN()

/** @defgroup stlab_algorithm_reverse reverse
 *  @ingroup stlab_algorithm
 *  @brief Reverse algorithms for bidirectional iterator ranges.
 *  @{
 */

/// Reverses the elements in `range`.
///
/// Complexity: linear in the number of elements.
template <class BidirectionalRange>
inline void reverse(BidirectionalRange& range) {
    std::reverse(std::begin(range), std::end(range));
}

/// Copies the elements of `range` in reverse order to `result`.
///
/// Complexity: linear in the number of elements.
template <class BidirectionalRange, class OutputIterator>
inline void reverse_copy(BidirectionalRange& range, OutputIterator result) {
    std::reverse_copy(std::begin(range), std::end(range), result);
}

/// Copies the elements of `range` in reverse order to `result`.
///
/// Complexity: linear in the number of elements.
template <class BidirectionalRange, class OutputIterator>
inline void reverse_copy(const BidirectionalRange& range, OutputIterator result) {
    std::reverse_copy(std::begin(range), std::end(range), result);
}

/// Reverses the range `[f, l)` until `m` is reached. Returns a range `[a, b)` of the unreversed
/// subrange such that either `a == m` or `b == m`.
///
/// Complexity: linear in the number of elements exchanged.
template <typename I> // I models BidirectionalIterator
auto reverse_until(I f, I m, I l) -> std::pair<I, I> {
    while (f != m && m != l) {
        --l;
        std::iter_swap(f, l);
        ++f;
    }

    return std::pair<I, I>(f, l);
}

/** @} */

STLAB_VERSION_NAMESPACE_END()
} // namespace stlab

#endif // STLAB_ALGORITHM_REVERSE_HPP
