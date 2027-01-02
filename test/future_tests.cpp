/*
    Copyright 2015 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

/**************************************************************************************************/

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>

#include <doctest/doctest.h>

#include <stlab/concurrency/await.hpp>
#include <stlab/concurrency/default_executor.hpp>
#include <stlab/concurrency/executor_base.hpp>
#include <stlab/concurrency/future.hpp>
#include <stlab/concurrency/immediate_executor.hpp>
#include <stlab/concurrency/ready_future.hpp>
#include <stlab/test/model.hpp>
#include <stlab/utility.hpp>

#include "future_test_helper.hpp"

using namespace std;
using namespace stlab;
using namespace future_test_helper;

/**************************************************************************************************/

TEST_CASE("future_package_preserves_const_reference_argument_category") {
    /// Distinguishes lvalue and rvalue arguments.
    struct reference_category {
        /// Returns the lvalue argument category.
        auto operator()(const int&) const noexcept -> int { return 1; }
        /// Returns the rvalue argument category.
        auto operator()(const int&&) const noexcept -> int { return 2; }
    };

    auto [producer, result] = package<int(const int&)>(immediate_executor, reference_category{});
    const int argument = 17;
    producer(argument);

    REQUIRE(result.is_ready());
    CHECK(result.get_ready() == 1);
}

TEST_CASE("future_package_mutable_reference_updates_argument") {
    auto [producer, result] =
        package<int(int&)>(immediate_executor, [](int& value) noexcept -> int { return ++value; });
    int argument = 17;
    producer(argument);

    REQUIRE(result.is_ready());
    CHECK(result.get_ready() == 18);
    CHECK(argument == 18);
}

TEST_CASE("future_failure_wait_rejects_success" * doctest::should_fail()) {
    test_fixture<int> fixture;
    auto input = make_ready_future<int>(42, immediate_executor);
    fixture.wait_until_future_fails<test_exception>(std::move(input));
}

TEST_CASE("future_executor_pair_preserves_borrowed_callable") {
    /// Tracks whether this object was used as a move source.
    struct move_probe {
        bool moved_from = false;
        /// Creates an unmoved probe.
        move_probe() = default;
        /// Copies the probe state.
        move_probe(const move_probe&) = default;
        /// Marks the source as moved from and creates an unmoved probe.
        move_probe(move_probe&& source) noexcept { source.moved_from = true; }
    };
    auto task = [probe = move_probe{}](auto input) -> int {
        if (probe.moved_from) return -1;
        if constexpr (std::is_same_v<decltype(input), int>) {
            return input + 7;
        } else if constexpr (std::is_same_v<decltype(input), std::unique_ptr<int>>) {
            return *input + 7;
        } else {
            auto result = await(std::move(input));
            if constexpr (std::is_same_v<decltype(result), int>)
                return result + 7;
            else
                return *result + 7;
        }
    };
    future<int> result;
    SUBCASE("copyable then lvalue") {
        auto input = make_ready_future<int>(2, immediate_executor);
        result = input | (executor{immediate_executor} & task);
    }
    SUBCASE("copyable then rvalue") {
        auto input = make_ready_future<int>(2, immediate_executor);
        result = std::move(input) | (executor{immediate_executor} & task);
    }
    SUBCASE("copyable recover lvalue") {
        auto input = make_ready_future<int>(2, immediate_executor);
        result = input ^ (executor{immediate_executor} & task);
    }
    SUBCASE("copyable recover rvalue") {
        auto input = make_ready_future<int>(2, immediate_executor);
        result = std::move(input) ^ (executor{immediate_executor} & task);
    }
    SUBCASE("move-only then") {
        auto input =
            make_ready_future<std::unique_ptr<int>>(std::make_unique<int>(2), immediate_executor);
        result = std::move(input) | (executor{immediate_executor} & task);
    }
    SUBCASE("move-only recover") {
        auto input =
            make_ready_future<std::unique_ptr<int>>(std::make_unique<int>(2), immediate_executor);
        result = std::move(input) ^ (executor{immediate_executor} & task);
    }
    REQUIRE(result.is_ready());
    CHECK(result.get_ready() == 9);
    CHECK(task(0) == 7);
}

TEST_CASE("future_void_get_ready_returns_void") {
    using future_t = future<void>;

    static_assert(std::is_void_v<decltype(std::declval<future_t&>().get_ready())>);
    static_assert(std::is_void_v<decltype(std::declval<const future_t&>().get_ready())>);
    static_assert(std::is_void_v<decltype(std::declval<future_t&&>().get_ready())>);

    auto [producer, input] = package<void()>(immediate_executor, []() -> auto {});
    producer();
    REQUIRE(input.is_ready());

    input.get_ready();
    std::as_const(input).get_ready();
    std::move(input).get_ready();
}

TEST_CASE("future_move_only_extraction_overloads") {
    using value_t = std::unique_ptr<int>;
    using future_t = future<value_t>;

    static_assert(
        std::is_same_v<decltype(&future_t::get_try), std::optional<value_t> (future_t::*)() &>);
    static_assert(std::is_same_v<decltype(&future_t::get_ready), value_t (future_t::*)() &&>);
}

TEST_CASE("future_move_only_get_try_preserves_pending_value") {
    auto [promise, input] = package<std::unique_ptr<int>()>(
        immediate_executor, []() -> auto { return std::make_unique<int>(42); });

    REQUIRE_FALSE(input.get_try().has_value());
    REQUIRE_FALSE(input.get_try().has_value());
    REQUIRE(input.valid());
    REQUIRE_FALSE(input.is_ready());

    promise();

    auto value = input.get_try();
    REQUIRE(value.has_value());
    REQUIRE(*value);
    REQUIRE(**value == 42);
}

TEST_CASE("future_move_only_get_ready_extracts_value") {
    auto [promise, input] = package<std::unique_ptr<int>()>(
        immediate_executor, []() -> auto { return std::make_unique<int>(42); });
    promise();
    REQUIRE(input.is_ready());

    auto value = std::move(input).get_ready();
    REQUIRE(value);
    REQUIRE(*value == 42);
}

TEST_CASE("future_move_only_extraction_rethrows_stored_exception") {
    auto [promise, input] = package<std::unique_ptr<int>()>(
        immediate_executor, []() -> std::unique_ptr<int> { throw test_exception("failure"); });
    promise();
    REQUIRE(input.is_ready());

    SUBCASE("polling") { REQUIRE_THROWS_AS((void)input.get_try(), test_exception); }
    SUBCASE("ready extraction") {
        REQUIRE_THROWS_AS((void)std::move(input).get_ready(), test_exception);
    }
}

TEST_CASE("future_copyable_extraction_preserves_shared_value") {
    auto input = make_ready_future<std::string>("value", immediate_executor);
    const auto shared = input;

    REQUIRE(shared.get_try() == std::optional<std::string>{"value"});
    REQUIRE(shared.get_ready() == "value");
    REQUIRE(std::move(input).get_try() == std::optional<std::string>{"value"});
    // Copyable extraction preserves the state while another future owns it.
    // NOLINTNEXTLINE(bugprone-use-after-move)
    REQUIRE(std::move(input).get_ready() == "value");
    REQUIRE(shared.get_ready() == "value");
}

TEST_CASE("future_packaged_task_move_assignment_abandons_previous_result") {
    auto [producer, abandoned] = package<int()>(immediate_executor, []() -> auto { return 1; });
    auto [replacement_producer, replacement] =
        package<int()>(immediate_executor, []() -> auto { return 2; });

    producer = std::move(replacement_producer);

    REQUIRE(abandoned.is_ready());
    try {
        (void)abandoned.get_ready();
        FAIL("Expected broken_promise");
    } catch (const future_error& error) {
        REQUIRE(error.code() == future_error_codes::broken_promise);
    }
    // A moved-from producer is intentionally queried for cancellation.
    // NOLINTNEXTLINE(bugprone-use-after-move)
    REQUIRE(replacement_producer.canceled());
    REQUIRE_FALSE(replacement.is_ready());

    producer();
    REQUIRE(replacement.get_ready() == 2);
}

TEST_CASE("future_packaged_task_empty_assignment_abandons_previous_result") {
    auto [producer, abandoned] = package<int()>(immediate_executor, []() -> auto { return 1; });

    producer = packaged_task<>{};

    REQUIRE(producer.canceled());
    REQUIRE(abandoned.is_ready());
    try {
        (void)abandoned.get_ready();
        FAIL("Expected broken_promise");
    } catch (const future_error& error) {
        REQUIRE(error.code() == future_error_codes::broken_promise);
    }
}

TEST_CASE("future_packaged_task_self_move_preserves_result") {
    auto [producer, result] = package<int()>(immediate_executor, []() -> auto { return 42; });
    auto& alias = producer;

    producer = std::move(alias);

    REQUIRE_FALSE(producer.canceled());
    REQUIRE_FALSE(result.is_ready());

    producer();
    REQUIRE(result.get_ready() == 42);
}

template <class T>
inline auto promise_future() {
    return package<T(T)>(immediate_executor,
                         [](auto&& x) -> decltype(x) { return std::forward<decltype(x)>(x); });
}

TEST_CASE("rvalue_through_continuation") {
    //"running passing rvalue to continuation");

    annotate_counters counters;

    auto pf = promise_future<annotate>();
    pf.first(annotate(counters));
    (void)pf.second.then([](const annotate&) -> auto {}); // copy happens here!

    std::cout << counters;
}

TEST_CASE("async_lambda_arguments") {
    {
        //"running async lambda argument of type rvalue -> value");

        annotate_counters counters;
        (void)async(immediate_executor, [](const annotate&) -> auto {}, annotate(counters));
        REQUIRE(counters.remaining() == 0);
        REQUIRE(counters._copy_ctor == 0);
    }

#if 0
    // These test disabled because clang-tidy insists on rewriting the by argument value to const&.
    {
        //"running async lambda argument of type lvalue -> value");

        annotate_counters counters;
        annotate const x(counters);
        (void)async(immediate_executor, [](const annotate&) {}, x);
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }

    {
        //"running async lambda argument of type ref -> value");

        annotate_counters counters;
        annotate x(counters);
        (void)async(immediate_executor, [](const annotate&) {}, std::ref(x));
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }

    {
        //"running async lambda argument of type cref -> value");

        annotate_counters counters;
        annotate const x(counters);
        (void)async(immediate_executor, [](const annotate&) {}, std::cref(x));
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }
#endif
//-------
#if 0
    {
    // EXPECTED WILL NOT COMPILE
        //"running async lambda argument of type rvalue -> &");

        annotate_counters counters;
        async(immediate_executor, [](annotate&){ }, annotate(counters));
        REQUIRE(counters.remaining() == 0);
        REQUIRE(counters._copy_ctor == 0);
    }

    {
        //"running async lambda argument of type lvalue -> &");

        annotate_counters counters;
        annotate x(counters);
        async(immediate_executor, [](annotate&){ }, x);
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }
#endif

    {
        //"running async lambda argument of type ref -> &");

        annotate_counters counters;
        annotate x(counters);
        (void)async(immediate_executor, [](annotate&) -> auto {}, std::ref(x));
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 0);
    }

#if 0
    // EXPECTED WILL NOT COMPILE
    {
    //"running async lambda argument of type cref -> &");

    annotate_counters counters;
    annotate x(counters);
    async(immediate_executor, [](annotate&){ }, std::cref(x));
    REQUIRE(counters.remaining() == 1);
    REQUIRE(counters._copy_ctor == 1);
    }
#endif
    //-------
    {
        //"running async lambda argument of type rvalue -> const&");

        annotate_counters counters;
        (void)async(immediate_executor, [](const annotate&) -> auto {}, annotate(counters));
        REQUIRE(counters.remaining() == 0);
        REQUIRE(counters._copy_ctor == 0);
    }

    {
        //"running async lambda argument of type lvalue -> const&");

        annotate_counters counters;
        annotate const x(counters);
        (void)async(immediate_executor, [](const annotate&) -> auto {}, x);
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }

    {
        //"running async lambda argument of type ref -> const&");

        annotate_counters counters;
        annotate x(counters);
        (void)async(immediate_executor, [](const annotate&) -> auto {}, std::ref(x));
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 0);
    }

    {
        //"running async lambda argument of type cref -> const&");

        annotate_counters counters;
        annotate const x(counters);
        (void)async(immediate_executor, [](const annotate&) -> auto {}, std::cref(x));
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 0);
    }
    //-------
    {
        //"running async lambda argument of type rvalue -> &&");

        annotate_counters counters;
        (void)async(immediate_executor, [](annotate&&) -> auto {}, annotate(counters));
        REQUIRE(counters.remaining() == 0);
        REQUIRE(counters._copy_ctor == 0);
    }

    {
        //"running async lambda argument of type lvalue -> &&");

        annotate_counters counters;
        annotate const x(counters);
        (void)async(immediate_executor, [](annotate&&) -> auto {}, x);
        REQUIRE(counters.remaining() == 1);
        REQUIRE(counters._copy_ctor == 1);
    }

#if 0
    // EXPECTED WILL NOT COMPILE
    {
    //"running async lambda argument of type ref -> &&");

    annotate_counters counters;
    annotate x(counters);
    async(immediate_executor, [](annotate&&){ }, std::ref(x));
    REQUIRE(counters.remaining() == 1);
    REQUIRE(counters._copy_ctor == 0);
    }

    {
    //"running async lambda argument of type cref -> &&");

    annotate_counters counters;
    annotate x(counters);
    async(immediate_executor, [](annotate&&){ }, std::cref(x));
    REQUIRE(counters.remaining() == 1);
    REQUIRE(counters._copy_ctor == 0);
    }
#endif
}

/**************************************************************************************************/

TEST_CASE_TEMPLATE("future_default_constructed", T, void, int, stlab::move_only) {
    auto sut = future<T>();
    REQUIRE(sut.valid() == false);
    REQUIRE(sut.is_ready() == false);
}

TEST_CASE_TEMPLATE("future_constructed_minimal_fn", T, int, double) {
    test_setup const setup;
    {
        auto sut = async(make_executor<0>(), []() -> T { return T(0); });
        REQUIRE(sut.valid() == true);

        sut.reset();
        REQUIRE(sut.valid() == false);
        REQUIRE(sut.is_ready() == false);
    }
    REQUIRE(custom_scheduler<0>::usage_counter() == 1);
}

TEST_CASE_TEMPLATE("future_constructed_minimal_fn_with_parameters", T, int, double) {
    test_setup const setup;
    {
        auto sut = async(make_executor<0>(), [](auto x) -> T { return x + T(0); }, T(42));
        REQUIRE(sut.valid() == true);

        auto result = await(std::move(sut));

        CHECK(result == T(42) + T(0));
    }
    REQUIRE(custom_scheduler<0>::usage_counter() == 1);
}

TEST_CASE("future_constructed_minimal_fn_moveonly") {
    //"running future with move only type");

    test_setup const setup;
    {
        auto sut =
            async(make_executor<0>(), []() -> stlab::move_only { return stlab::move_only{42}; });
        REQUIRE(sut.valid() == true);

        auto result = await(std::move(sut));

        REQUIRE(result.member() == 42);
    }
    REQUIRE(custom_scheduler<0>::usage_counter() == 1);
}

TEST_CASE("future_equality_tests") {
    //"running future equality tests");
    {
        future<int> const a;
        future<int> const b;
        REQUIRE(a == b);
        REQUIRE(!(a != b));
    }

    {
        future<void> const a;
        future<void> const b;
        REQUIRE(a == b);
        REQUIRE(!(a != b));
    }

    {
        future<move_only> const a;
        future<move_only> const b;
        REQUIRE(a == b);
        REQUIRE(!(a != b));
    }

    {
        future<int> const a = async(default_executor, []() -> auto { return 42; });
        const auto& b = a;
        REQUIRE(a == b);
    }
    {
        future<void> const a = async(default_executor, []() -> auto {});
        const auto& b = a;
        REQUIRE(a == b);
    }

    {
        future<int> const a = async(default_executor, []() -> auto { return 42; });
        future<int> const b = async(default_executor, []() -> auto { return 42; });
        REQUIRE(a != b);
    }
    {
        future<void> const a = async(default_executor, []() -> auto {});
        future<void> const b = async(default_executor, []() -> auto {});
        REQUIRE(a != b);
    }
    {
        future<move_only> const a = async(default_executor, []() -> auto { return move_only(42); });
        future<move_only> const b;
        REQUIRE(a != b);
    }
}

TEST_CASE("future_swap_tests") {
    {
        auto a = package<int(int)>(immediate_executor, [](int a) -> auto { return a + 2; });
        auto b = package<int(int)>(immediate_executor, [](int a) -> auto { return a + 4; });

        std::swap(a, b);

        a.first(1);
        b.first(2);

        REQUIRE(*a.second.get_try() == 5);
        REQUIRE(*b.second.get_try() == 4);
    }
    {
        int x(0);
        int y(0);
        auto a = package<void(int)>(immediate_executor, [&x](int a) -> auto { x = a + 2; });
        auto b = package<void(int)>(immediate_executor, [&y](int a) -> auto { y = a + 4; });

        std::swap(a, b);

        a.first(1);
        b.first(2);

        REQUIRE(y == 5);
        REQUIRE(x == 4);
    }
    {
        auto a = package<move_only(int)>(immediate_executor,
                                         [](int a) -> auto { return move_only(a + 2); });
        auto b = package<move_only(int)>(immediate_executor,
                                         [](int a) -> auto { return move_only(a + 4); });

        std::swap(a, b);

        a.first(1);
        b.first(2);

        auto result_a = a.second.get_try();
        auto result_b = b.second.get_try();
        if (result_a && result_b) {
            CHECK(result_a->member() == 5);
            CHECK(result_b->member() == 4);
        } else {
            FAIL("Expected both packaged results to be ready");
        }
    }
}

TEST_CASE_FIXTURE(test_fixture<int>, "future_get_try_refref") {
    sut = async(default_executor, []() -> auto {
              return 42;
          }).then([](int) -> int {
                throw test_exception("failure");
            }).recover([](auto&& f) -> auto {
        try {
            std::forward<decltype(f)>(f).get_try();
            return 0;
        } catch (const test_exception&) {
            return 42;
        }
    });

    wait_until_future_completed(copy(sut));
    REQUIRE(*sut.get_try() == 42);
}
TEST_CASE("future_wait_copyable_value") {
    //"future wait with copyable value");
    auto answer = []() -> auto { return 42; };

    stlab::future<int> f = stlab::async(stlab::default_executor, answer);

    REQUIRE(stlab::await(std::move(f)) == 42);
}

TEST_CASE("future_wait_moveonly_value") {
    //"future wait with moveonly value");
    auto answer = []() -> auto { return stlab::move_only(42); };

    stlab::future<stlab::move_only> f = stlab::async(stlab::default_executor, answer);

    REQUIRE(stlab::await(std::move(f)).member() == 42);
}

TEST_CASE("future_wait_void") {
    //"future wait with void");
    int v = 0;
    auto answer = [&]() -> auto { v = 42; };

    stlab::future<void> f = stlab::async(stlab::default_executor, answer);

    stlab::await(std::move(f));
    REQUIRE(v == 42);
}

TEST_CASE("future_wait_void_with_timeout") {
    //"future wait with void");
    int v = 0;
    auto answer = [&]() -> auto { v = 42; };

    stlab::future<void> f = stlab::async(stlab::default_executor, answer);

    auto r = stlab::await_for(std::move(f), std::chrono::seconds(2));
    REQUIRE(v == 42);
    REQUIRE(r.is_ready());
}

TEST_CASE("future_wait_void_with_timeout_reached") {
    //"future wait with void with a timeout");
    auto answer = [&]() -> auto {
        invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(500)); });
    };

    stlab::future<void> f = stlab::async(stlab::default_executor, answer);
    f = stlab::await_for(std::move(f), std::chrono::milliseconds(100));
    REQUIRE(!f.is_ready());
    stlab::await(std::move(f));
}

TEST_CASE("future_wait_int_with_timeout_reached") {
    //"future wait with int with a timeout");
    auto answer = [&]() -> auto {
        stlab::invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(500)); });
        return 42;
    };

    stlab::future<int> f = stlab::async(stlab::default_executor, answer);
    f = stlab::await_for(std::move(f), std::chrono::milliseconds(100));
    REQUIRE(!f.is_ready());
    REQUIRE(stlab::await(std::move(f)) == 42);
}

TEST_CASE("future_wait_move_only_with_timeout_reached") {
    //"future wait with move_only with a timeout");
    auto answer = [&]() -> auto {
        stlab::invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(500)); });
        return move_only(42);
    };

    stlab::future<move_only> f = stlab::async(stlab::default_executor, answer);
    f = stlab::await_for(std::move(f), std::chrono::milliseconds(100));
    REQUIRE(!f.is_ready());
    REQUIRE(stlab::await(std::move(f)).member() == 42);
}

TEST_CASE("future_wait_copyable_value_error_case") {
    //"future wait with copyable value error case");
    auto answer = []() -> int { throw test_exception("failure"); };

    stlab::future<int> f = stlab::async(stlab::default_executor, answer);

    REQUIRE_THROWS_AS(stlab::await(std::move(f)), test_exception);
}

TEST_CASE("future_wait_moveonly_value_error_case") {
    //"future wait with moveonly value");
    auto answer = []() -> stlab::move_only { throw test_exception("failure"); };

    stlab::future<stlab::move_only> f = stlab::async(stlab::default_executor, answer);

    REQUIRE_THROWS_AS(stlab::await(std::move(f)), test_exception);
}

TEST_CASE("future_wait_void_error_case") {
    //"future wait with void error case");

    auto answer = []() -> auto { throw test_exception("failure"); };

    stlab::future<void> f = stlab::async(stlab::default_executor, answer);

    REQUIRE_THROWS_AS(stlab::await(std::move(f)), test_exception);
}

TEST_CASE("future_wait_void_error_case_with_timeout") {
    //"future wait with void error case with timeout");

    auto answer = []() -> auto { throw test_exception("failure"); };

    stlab::future<void> f = stlab::async(stlab::default_executor, answer);

    REQUIRE_THROWS_AS(stlab::await_for(std::move(f), std::chrono::seconds(60)).get_try(),
                      test_exception);
}

TEST_CASE("future_wait_copyable_value_timeout") {
    //"future wait with copyable value with timeout");
    auto answer = []() -> auto {
        stlab::invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::seconds(1)); });
        return 42;
    };

    stlab::future<int> f = stlab::async(stlab::default_executor, answer);

    auto r = stlab::await_for(std::move(f), std::chrono::milliseconds(500));
    // timeout should have been reached
    REQUIRE(!r.is_ready());
}

TEST_CASE("future_wait_moveonly_value_and_timeout") {
    //"future wait with moveonly value");
    auto answer = []() -> auto {
        stlab::invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
        return stlab::move_only(42);
    };

    stlab::future<stlab::move_only> f = stlab::async(stlab::default_executor, answer);
    auto r = stlab::await_for(std::move(f), std::chrono::milliseconds(500));
    REQUIRE(r.is_ready());
    auto value = r.get_try();
    if (value)
        CHECK(value->member() == 42);
    else
        FAIL("Expected the awaited value to be ready");
}

namespace {
bool always_true{true}; // used to avoid unused variable warning
}

TEST_CASE("future_wait_moveonly_value_error_case_and_timeout") {
    //"future wait with moveonly value and timeout set");
    auto answer = []() -> auto {
        if (always_true) throw test_exception("failure");
        return stlab::move_only(42);
    };

    stlab::future<stlab::move_only> f = stlab::async(stlab::default_executor, answer);

    auto r = stlab::await_for(std::move(f), std::chrono::seconds(500));
    REQUIRE_THROWS_AS((void)r.get_try(), test_exception);
}

TEST_CASE("future_int_detach_without_execution") {
    //"future int detach without execution");
    annotate_counters counter;
    bool check = true;
    {
        auto p = package<int()>(immediate_executor, []() -> auto { return 42; });
        p.second.then([a = annotate(counter), &_check = check](int) -> auto { _check = false; })
            .detach();
    }
    std::cout << counter;

    REQUIRE(counter.remaining() == 0u);
    REQUIRE(check);
}

TEST_CASE("future_move_only_detach_without_execution") {
    //"future move_only detach without execution");
    annotate_counters counter;
    bool check = true;
    {
        auto p = package<move_only()>(immediate_executor, []() -> auto { return move_only{42}; });
        auto r = std::move(p.second).then(
            [a = annotate(counter), &_check = check](auto&&) -> auto { _check = false; });
        std::move(r).detach();
    }
    std::cout << counter;

    REQUIRE(counter.remaining() == 0u);
    REQUIRE(check);
}

TEST_CASE("future_void_detach_without_execution") {
    //"future void detach without execution");
    annotate_counters counter;
    bool check = true;
    {
        auto p = package<void()>(immediate_executor, []() -> auto {});
        p.second.then([a = annotate(counter), &_check = check]() -> auto { _check = false; })
            .detach();
    }
    std::cout << counter;

    REQUIRE(counter.remaining() == 0u);
    REQUIRE(check);
}

TEST_CASE("future_int_detach_with_execution") {
    //"future int detach with execution");
    annotate_counters counter;
    int result = 0;
    {
        auto p = package<int()>(stlab::immediate_executor, []() -> auto { return 42; });
        p.second
            .then([a = stlab::annotate(counter), &_result = result](int x) -> auto { _result = x; })
            .detach();
        p.first();
    }
    std::cout << counter;

    REQUIRE(counter._dtor == counter._move_ctor + 1);
    REQUIRE(result == 42);
}

TEST_CASE("future_void_detach_with_execution") {
    //"future void detach with execution");
    annotate_counters counter;
    bool check = false;
    {
        auto p = package<void()>(stlab::immediate_executor, []() -> auto {});
        p.second.then([a = stlab::annotate(counter), &_check = check]() -> auto { _check = true; })
            .detach();
        p.first();
    }
    std::cout << counter;

    REQUIRE(counter._dtor == counter._move_ctor + 1);
    REQUIRE(check);
}

TEST_CASE("future_move_only_detach_with_execution") {
    //"future move_only detach with execution");
    annotate_counters counter;
    int result = 0;
    {
        auto p =
            package<move_only()>(stlab::immediate_executor, []() -> auto { return move_only{42}; });
        auto r = std::move(p.second).then([a = stlab::annotate(counter), &_result = result](
                                              auto&& x) -> auto { _result = x.member(); });
        std::move(r).detach();
        p.first();
    }
    std::cout << counter;

    REQUIRE(counter._dtor == counter._move_ctor + 1);
    REQUIRE(result == 42);
}

TEST_CASE("future_reduction_cancellation") {
    //"future reduction cancellation");

    optional<packaged_task<>> _hold;

    auto f = async(immediate_executor, []() -> auto { return 42; }) | [&](int x) -> auto {
        auto [promise_, future_] =
            package<int()>(immediate_executor, [x]() -> auto { return x + 1; });
        _hold = std::move(promise_);
        return std::move(future_);
    };

    if (_hold)
        CHECK_FALSE(_hold->canceled());
    else
        FAIL("Expected the retained producer");

    f.reset(); // cancel the future

    if (_hold)
        CHECK(_hold->canceled());
    else
        FAIL("Expected the retained producer after cancellation");
}

TEST_CASE("future_reduction_with_mutable_task") {
    //"future reduction with mutable task");

    auto func = [i = 0]() mutable -> auto {
        i++;
        return i;
    };

    auto result = stlab::async(stlab::default_executor, [func = std::move(func)]() mutable -> auto {
        func();

        return stlab::async(stlab::default_executor,
                            [func = std::move(func)]() mutable -> auto { return func(); });
    });

    REQUIRE(stlab::await(std::move(result)) == 2);
}

TEST_CASE("future_reduction_with_mutable_void_task") {
    //"future reduction with mutable task");

    std::atomic_int check{0};
    auto func = [&check]() mutable -> auto { ++check; };

    auto result = stlab::async(stlab::default_executor, [func = std::move(func)]() mutable -> auto {
        func();

        return stlab::async(stlab::default_executor,
                            [func = std::move(func)]() mutable -> auto { func(); });
    });

    static_cast<void>(stlab::await(std::move(result)));

    REQUIRE(check == 2);
}

TEST_CASE("future_reduction_with_move_only_mutable_task") {
    //"future reduction with move only mutable task");

    auto func = [i = move_only{0}]() mutable -> auto {
        i = move_only{i.member() + 1};
        return std::move(i);
    };

    auto result = stlab::async(stlab::default_executor, [func = std::move(func)]() mutable -> auto {
        func();

        return stlab::async(stlab::default_executor,
                            [func = std::move(func)]() mutable -> auto { return func(); });
    });

    REQUIRE(stlab::await(std::move(result)).member() == 2);
}

TEST_CASE("future_reduction_with_move_only_mutable_void_task") {
    //"future reduction with move only mutable void task");

    int check{0};
    auto func = [i = move_only{0}, &check]() mutable -> auto {
        i = move_only{i.member() + 1};
        check += i.member();
    };

    auto result = stlab::async(stlab::default_executor, [func = std::move(func)]() mutable -> auto {
        func();

        return stlab::async(stlab::default_executor,
                            [func = std::move(func)]() mutable -> auto { return func(); });
    });

    static_cast<void>(stlab::await(std::move(result)));

    REQUIRE(check == 3);
}

TEST_CASE("future_reduction_executor") {
    //"future reduction executor should propagate from outermost future");

    size_t outer_count{0};
    size_t inner_count{0};
    auto outer_executor{[&](auto&& f) -> auto {
        ++outer_count;
        std::forward<decltype(f)>(f)();
    }};
    auto inner_executor{[&](auto&& f) -> auto {
        ++inner_count;
        std::forward<decltype(f)>(f)();
    }};

    auto f = make_ready_future(5, outer_executor) |
             [&](int x) -> auto { return make_ready_future(x, inner_executor); };

    REQUIRE(outer_count == 1u);
    REQUIRE(inner_count == 0u);

    auto f1 = f | [](int x) -> auto { return x; };

    REQUIRE(outer_count == 2u);
    REQUIRE(inner_count == 0u);
    REQUIRE(*f1.get_try() == 5);
}

TEST_CASE("future_await_regression") {
    future<unique_ptr<int>> f =
        async(default_executor, []() -> auto { return std::make_unique<int>(42); });
    f = std::move(f).then([](unique_ptr<int> p) -> auto {
        if (p) ++(*p);
        return make_ready_future(std::move(p), default_executor);
    });
}
