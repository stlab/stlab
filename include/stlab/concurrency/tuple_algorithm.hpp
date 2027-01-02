/*
    Copyright 2015 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
    Author: Felix Petriconi
*/

#ifndef STLAB_CONCURRENCY_TUPLE_ALGORITHM_HPP
#define STLAB_CONCURRENCY_TUPLE_ALGORITHM_HPP

/// @file
/// Future-combiner tuple vocabulary and compatibility with the generic tuple algorithms.
#include <stlab/algorithm/tuple.hpp> // IWYU pragma: export
#include <stlab/config.hpp>

#include <cstddef>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

// Keep the inline namespace macros; https://github.com/llvm/llvm-project/issues/256222.
// Remove this suppression when macro-aware fixes preserve the version namespace.
// NOLINTNEXTLINE(modernize-concat-nested-namespaces)
namespace stlab {
STLAB_VERSION_NAMESPACE_BEGIN()

/// A future-combiner slot representing a `void` result.
class placeholder {};

/// Returns the first matching tuple index, or the legacy absent index `max(size, 1)`.
///
/// - Complexity: At most the tuple size in predicate invocations and stack space.
template <class T, class P>
[[deprecated("Use stlab::tuple_find_if from <stlab/algorithm/tuple.hpp>; empty tuples return 0.")]]
auto tuple_find(const T& tuple, P predicate) -> std::size_t {
    if constexpr (std::tuple_size_v<T> == 0)
        return 1;
    else
        return stlab::tuple_find_if(tuple, std::move(predicate));
}

/// Applies `function` to the indexed tuple element, or returns `fallback`.
///
/// - Complexity: At most the tuple size in comparisons and stack space, plus one invocation.
template <class T, class F, class D>
[[deprecated("Use stlab::tuple_get from <stlab/algorithm/tuple.hpp>.")]]
auto get_i(T& tuple, std::size_t index, F function, D&& fallback) {
    return stlab::tuple_get(tuple, index, std::move(function), std::forward<D>(fallback));
}

/// Invokes `function` on the indexed tuple element, or does nothing if absent.
///
/// - Complexity: At most the tuple size in comparisons and stack space, plus one invocation.
template <class T, class F>
[[deprecated("Use stlab::tuple_invoke from <stlab/algorithm/tuple.hpp>.")]]
void void_i(T& tuple, std::size_t index, F&& function) {
    stlab::tuple_invoke(tuple, index, std::forward<F>(function));
}

namespace detail {

/// Invokes `function` with values extracted from the indexed optional result slots.
///
/// - Precondition: Each selected optional contains a value.
/// - Complexity: One move per selected value and one invocation.
template <class F, class T, std::size_t... I>
constexpr auto apply_optional_indexed_impl(F&& function, T&& tuple, std::index_sequence<I...>)
    -> decltype(auto) {
    // Forwarding selects each distinct slot's category; it does not move the tuple.
    // NOLINTNEXTLINE(bugprone-use-after-move)
    return std::forward<F>(function)(std::move(*std::get<I>(std::forward<T>(tuple)))...);
}

/// Invokes `function` with the engaged optional slots selected by `Indices`.
///
/// - Precondition: Each selected optional contains a value.
/// - Complexity: One move per selected value and one invocation.
template <class Indices, class F, class T>
constexpr auto apply_optional_indexed(F&& function, T&& tuple) -> decltype(auto) {
    return apply_optional_indexed_impl(std::forward<F>(function), std::forward<T>(tuple),
                                       Indices{});
}

/// Selects index `N` for a non-placeholder result slot.
template <class T, std::size_t N>
struct map_placeholder {
    using type = std::index_sequence<N>;
};

/// Omits index `N` for a void result slot.
template <std::size_t N>
struct map_placeholder<placeholder, N> {
    using type = std::index_sequence<>;
};

/// Omits index `N` for an optional void result slot.
template <std::size_t N>
struct map_placeholder<std::optional<placeholder>, N> {
    using type = std::index_sequence<>;
};

} // namespace detail

/// A tuple replacing each `void` result with `placeholder`.
template <class... T>
using placeholder_tuple = std::tuple<std::conditional_t<std::is_void_v<T>, placeholder, T>...>;

/// Optional result slots replacing each `void` result with `placeholder`.
template <class... T>
using optional_placeholder_tuple =
    std::tuple<std::optional<std::conditional_t<std::is_void_v<T>, placeholder, T>>...>;

/// Invokes `function` with the tuple's stored arguments.
///
/// - Complexity: One invocation plus the tuple element accesses.
template <class F, class T>
constexpr auto apply_ignore_placeholders(F&& function, T&& tuple) -> decltype(auto) {
    return std::apply(std::forward<F>(function), std::forward<T>(tuple));
}

/// Maps tuple positions to index sequences that omit placeholder slots.
template <class T>
struct remove_placeholder {
    /// The index sequence selecting this slot, or empty for a placeholder.
    template <std::size_t I>
    struct function {
        using type = typename detail::map_placeholder<std::tuple_element_t<I, T>, I>::type;
    };
};

STLAB_VERSION_NAMESPACE_END()
} // namespace stlab

#endif
