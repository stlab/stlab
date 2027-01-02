/*
    Copyright 2022 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/
/**************************************************************************************************/

// header file included first to ensure it stands alone
#include <stlab/concurrency/progress.hpp>
#include <stlab/utility.hpp>

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

// boost
#include <doctest/doctest.h>

#include <stlab/test/model.hpp>

/**************************************************************************************************/

namespace {

/**************************************************************************************************/

// revisit - this should go into the library, but we're not certain of the form
template <class T, class R>
using enable_if_rvalue_reference_t = std::enable_if_t<std::is_rvalue_reference_v<T>, R>;

/// Moves the argument into the result.
template <class T>
auto sink_only(T&& a) -> enable_if_rvalue_reference_t<T&&, T> {
    return std::forward<T>(a);
}

/**************************************************************************************************/

} // namespace

/**************************************************************************************************/

using namespace std;
using namespace stlab;

/**************************************************************************************************/

TEST_CASE("copy_test") {
    annotate_counters counters;
    annotate a{counters};
    a = sink_only(std::move(a));
    REQUIRE(counters._copy_ctor == 0);
    REQUIRE(counters._copy_assign_lhs == 0);
    REQUIRE(counters._copy_assign_rhs == 0);
    a = sink_only(stlab::copy(a));
    REQUIRE(counters._copy_ctor == 1);
    REQUIRE(counters._copy_assign_lhs == 0);
    REQUIRE(counters._copy_assign_rhs == 0);
}

TEST_CASE("progress_tracker_self_assignment_preserves_step_count") {
    stlab::progress_tracker tracker;
    auto task = tracker([]() -> int { return 42; });
    REQUIRE(tracker.steps() == 1);
    REQUIRE(tracker.completed() == 0);

    const auto& same = task;
    task = same;

    CHECK(tracker.steps() == 1);
    CHECK(tracker.completed() == 0);
    CHECK(task() == 42);
    CHECK(tracker.completed() == 1);
}

TEST_CASE("for_each_argument_discards_results") {
    /// Reports unwanted operations on a returned result.
    struct returned_value {
        int& comma_calls;

        /// Records a comma operation on the result.
        auto operator,(int) const -> int {
            ++comma_calls;
            return 0;
        }
    };

    /// Records arguments using an rvalue-only callable.
    struct recorder {
        std::array<int, 3>& observed;
        std::size_t& calls;
        int& comma_calls;

        /// Records the argument in call order.
        auto operator()(int value) && -> returned_value {
            observed.at(calls++) = value;
            return {comma_calls};
        }

        /// Invocation requires an rvalue callable.
        auto operator()(int) & -> returned_value = delete;
    };

    std::array<int, 3> observed{};
    std::size_t calls = 0;
    int comma_calls = 0;
    for_each_argument(recorder{.observed = observed, .calls = calls, .comma_calls = comma_calls}, 1,
                      2, 3);
    for_each_argument(recorder{.observed = observed, .calls = calls, .comma_calls = comma_calls});

    const std::array expected{1, 2, 3};
    CHECK(observed == expected);
    CHECK(calls == 3);
    CHECK(comma_calls == 0);
}

/**************************************************************************************************/
