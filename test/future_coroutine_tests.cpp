/*
    Copyright 2015 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

/**************************************************************************************************/

#include <atomic>
#include <chrono>
#include <coroutine>
#include <exception>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include <doctest/doctest.h>

#include <stlab/concurrency/await.hpp>
#include <stlab/concurrency/default_executor.hpp>
#include <stlab/concurrency/future.hpp>
#include <stlab/concurrency/ready_future.hpp>
#include <stlab/test/model.hpp>

#include "cooperative_executor.hpp"
#include "future_test_helper.hpp"

using namespace std;
using namespace stlab;
using namespace future_test_helper;

auto get_the_answer() -> stlab::future<int> { co_return 42; }

TEST_CASE("future_coroutine_int") {
    auto w = get_the_answer();

    REQUIRE(42 == await(std::move(w)));
}

TEST_CASE("future_coroutine_exception_ptr_value") {
    auto expected = std::make_exception_ptr(test_exception("value"));
    SUBCASE("null exception pointer") { expected = nullptr; }
    SUBCASE("non-null exception pointer") {}

    auto coro = [](std::exception_ptr value) -> future<std::exception_ptr> { co_return value; };
    auto result = coro(expected);

    REQUIRE(result.is_ready());
    REQUIRE_FALSE(result.exception());
    REQUIRE(await(std::move(result)) == expected);
}

TEST_CASE("future_coroutine_exception_ptr_failure") {
    auto coro = []() -> future<std::exception_ptr> {
        co_return []() -> std::exception_ptr { throw test_exception("failure"); }();
    };
    auto result = coro();

    REQUIRE(result.is_ready());
    REQUIRE(result.exception());
    REQUIRE_THROWS_WITH_AS(await(std::move(result)), "failure", test_exception);
}

auto get_move_only_answer() -> stlab::future<move_only> { co_return move_only{42}; }

TEST_CASE("future_coroutine_move_only") {
    auto w = get_move_only_answer();
    auto r = await(std::move(w));

    REQUIRE(42 == r.member());
}

auto just_wait() -> stlab::future<void> { co_return; }

TEST_CASE("future_coroutine_void") {
    auto w = just_wait();

    REQUIRE_NOTHROW(await(std::move(w)));
}

auto get_the_answer_with_failure() -> stlab::future<int> {
    co_return co_await stlab::async(stlab::default_executor, []() -> int {
        invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(1000)); });
        throw test_exception("failure");
    });
}

TEST_CASE("future_coroutine_int_failure") {
    auto w = get_the_answer_with_failure();

    REQUIRE_THROWS_WITH_AS(await(std::move(w)), "failure", test_exception);
}

auto get_the_answer_move_only_with_failure() -> stlab::future<move_only> {
    co_return co_await stlab::async(stlab::default_executor, []() -> move_only {
        invoke_waiting(
            []() -> auto { std::this_thread::sleep_for(std::chrono::milliseconds(1000)); });
        throw test_exception("failure");
    });
}

TEST_CASE("future_coroutine_move_only_failure") {
    auto w = get_the_answer_move_only_with_failure();

    REQUIRE_THROWS_WITH_AS(await(std::move(w)), "failure", test_exception);
}

auto do_it(future<int> x, std::atomic_int& result) -> future<void> {
    result = co_await std::move(x);
    co_return;
}

TEST_CASE("future_coroutine_combined_void_int") {
    std::atomic_int intCheck{0};
    std::atomic_bool boolCheck{false};

    auto done = do_it(async(default_executor, []() -> auto { return 42; }), intCheck);
    auto hold = done.then([&boolCheck]() -> auto { boolCheck = true; });

    await(std::move(hold));

    REQUIRE(intCheck == 42);
    REQUIRE(boolCheck.load());
}

auto resume_on_executor_coroutine(future<int> f,
                                  std::atomic_int& result,
                                  std::atomic_int* executor_usage_count) -> future<void> {
    int v = co_await resume_on(make_executor<0>(), std::move(f));
    result = v;
    if (executor_usage_count) *executor_usage_count = custom_scheduler<0>::usage_counter();
    co_return;
}

TEST_CASE("resume_on_resumes_coroutine_on_given_executor") {
    custom_scheduler<0>::reset();
    std::atomic_int result{0};
    std::atomic_int executor_usage_count{0};

    auto fut = async(default_executor, []() -> auto { return 42; });
    auto done = resume_on_executor_coroutine(std::move(fut), result, &executor_usage_count);
    await(std::move(done));

    REQUIRE(result == 42);
    REQUIRE(executor_usage_count.load() >= 1);
}

namespace {

auto resume_on_default_executor() -> future<int> {
    auto result = co_await async(default_executor, []() -> auto {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        return 42;
    });
    co_return result;
}

auto resume_on_with_explicit_resume_on() -> future<int> {
    auto result = co_await resume_on(default_executor, async(default_executor, []() -> auto {
                                         std::this_thread::sleep_for(std::chrono::seconds(1));
                                         return 42;
                                     }));
    co_return result;
}

} // namespace

TEST_CASE("resume_on_with_cancelled_future") {
    {
        auto result(resume_on_default_executor());
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

TEST_CASE("resume_on_explicit_with_cancelled_future") {
    {
        auto result(resume_on_with_explicit_resume_on());
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

TEST_CASE("resume_on_already_ready_future_resumes_on_executor") {
    custom_scheduler<0>::reset();
    std::atomic_int result{0};
    std::atomic_int executor_usage_count{0};

    auto fut = make_ready_future(43, default_executor);
    auto done = resume_on_executor_coroutine(std::move(fut), result, &executor_usage_count);
    await(std::move(done));

    REQUIRE(result == 43);
    REQUIRE(executor_usage_count.load() >= 1);
}

namespace {

std::coroutine_handle<> g_escaped_handle;

struct escape_awaitable {
    [[nodiscard]] auto await_ready() const -> bool { return false; }
    void await_suspend(std::coroutine_handle<> ch) { g_escaped_handle = ch; }
    auto await_resume() -> int { return 0; }
};

auto escape_handle_then_resume() -> future<int> {
    int x = co_await escape_awaitable{};
    co_return x + 42;
}

} // namespace

TEST_CASE("generic_await_escape_then_resume_after_future_reset") {
    {
        auto f = escape_handle_then_resume();
        // Coroutine suspended at escape_awaitable; handle stored in global.
        REQUIRE(g_escaped_handle);
    }
    // Future destroyed; we gave up ownership so guard did not destroy the handle.
    REQUIRE(g_escaped_handle);
    g_escaped_handle.resume();
    // Coroutine completes; final_awaiter destroys the handle.
}

TEST_CASE("throwing_operation_in_coawait_future") {
    auto coro = []() -> future<int> {
        try {
            co_await make_exceptional_future<void>(
                std::make_exception_ptr(test_exception("failure")), default_executor);
        } catch (const test_exception&) {
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();
    REQUIRE(std::move(f).get_ready() == 1);
}

TEST_CASE("resume_on") {
    string sequence;
    auto coro = [&]() -> future<int> {
        sequence += "start;";
        co_await resume_on([&](auto&& task) -> auto {
            sequence += "resume;";
            task();
        });
        sequence += "finish;";
        co_return 42;
    };
    auto f = coro();
    REQUIRE(f.get_ready() == 42);
    REQUIRE(sequence == "start;resume;finish;");
}

TEST_CASE("resume_on_with_cancel") {
    test::cooperative_executor coop;
    string sequence;
    auto coro = [&]() -> future<void> {
        sequence += "start;";
        co_await resume_on(coop.executor());
        sequence += "finish;";
    };
    (void)coro(); // drop the result to cancel
    coop.execute_all();
    REQUIRE(sequence == "start;");
}

// --- Generic resume_on(executor, any_awaitable) tests ---

namespace {

std::coroutine_handle<> g_proxy_handle;

struct manual_complete_awaitable {
    [[nodiscard]] auto await_ready() const -> bool { return false; }
    void await_suspend(std::coroutine_handle<> ch) { g_proxy_handle = ch; }
    auto await_resume() -> int { return 7; }
    auto operator co_await() -> manual_complete_awaitable& { return *this; }
};

struct ready_value_awaitable {
    int value;
    [[nodiscard]] auto await_ready() const -> bool { return true; }
    void await_suspend(std::coroutine_handle<>) {}
    auto await_resume() -> int { return value; }
    auto operator co_await() -> ready_value_awaitable& { return *this; }
};

struct throwing_awaitable {
    [[nodiscard]] auto await_ready() const -> bool { return true; }
    void await_suspend(std::coroutine_handle<>) {}
    auto await_resume() -> int { throw test_exception("generic resume_on throw"); }
    auto operator co_await() -> throwing_awaitable& { return *this; }
};

struct suspend_throwing_awaitable {
    [[nodiscard]] auto await_ready() const -> bool { return false; }
    void await_suspend(std::coroutine_handle<> ch) { g_proxy_handle = ch; }
    auto await_resume() -> int { throw test_exception("generic resume_on suspend throw"); }
    auto operator co_await() -> suspend_throwing_awaitable& { return *this; }
};

struct manual_complete_void_awaitable {
    [[nodiscard]] auto await_ready() const -> bool { return false; }
    void await_suspend(std::coroutine_handle<> ch) { g_proxy_handle = ch; }
    void await_resume() {}
    auto operator co_await() -> manual_complete_void_awaitable& { return *this; }
};

// operator co_await() must run once on the suspend path (no probe + proxy double-call).
inline std::atomic<int> g_co_await_invocation_count{0};

struct co_await_counting_awaitable {
    struct awaiter {
        [[nodiscard]] auto await_ready() const noexcept -> bool { return false; }
        void await_suspend(std::coroutine_handle<> h) { g_proxy_handle = h; }
        auto await_resume() -> int { return 99; }
    };
    // Unqualified so awaiter_t<A> (via get_awaiter(declval<A&>())) matches stlab's traits.
    auto operator co_await() -> awaiter {
        ++g_co_await_invocation_count;
        return {};
    }
};

struct detached_test_coro {
    struct promise_type {
        auto get_return_object() -> detached_test_coro { return {}; }
        auto initial_suspend() noexcept -> std::suspend_never { return {}; }
        auto final_suspend() noexcept -> std::suspend_never { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() { std::terminate(); }
    };
};

} // namespace

TEST_CASE("resume_on_generic_single_co_await_on_suspend_path") {
    test::cooperative_executor coop;
    g_proxy_handle = nullptr;
    g_co_await_invocation_count.store(0);

    auto coro = [&]() -> future<int> {
        int x = co_await resume_on(coop.executor(), co_await_counting_awaitable{});
        co_return x;
    };
    auto f = coro();

    REQUIRE(g_proxy_handle);
    REQUIRE(g_co_await_invocation_count.load() == 1);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(await(std::move(f)) == 99);
    REQUIRE(g_co_await_invocation_count.load() == 1);
}

TEST_CASE("resume_on_generic_resumes_on_executor") {
    test::cooperative_executor coop;
    g_proxy_handle = nullptr;

    auto coro = [&]() -> future<int> {
        int x = co_await resume_on(coop.executor(), manual_complete_awaitable{});
        co_return x + 35;
    };
    auto f = coro();

    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(await(std::move(f)) == 42);
}

TEST_CASE("resume_on_generic_ready_awaitable_resumes_on_executor") {
    string sequence;
    auto exec = [&](auto&& task) -> auto {
        sequence += "exec;";
        task();
    };

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        int x = co_await resume_on(exec, ready_value_awaitable{99});
        sequence += "done;";
        co_return x;
    };
    auto f = coro();

    REQUIRE(sequence == "start;exec;done;");
    REQUIRE(f.get_ready() == 99);
}

// std::suspend_never is a direct awaiter (no operator co_await); resume_on must handle it.
// We use suspend_never (not suspend_always) so await_ready() is true and we take the
// immediate-completion path; suspend_always would suspend the proxy with nothing to resume it.
TEST_CASE("resume_on_generic_direct_awaiter_resumes_on_executor") {
    string sequence;
    auto exec = [&](auto&& task) -> auto {
        sequence += "exec;";
        task();
    };

    auto coro = [&]() -> future<void> {
        sequence += "start;";
        co_await resume_on(exec, std::suspend_never{});
        sequence += "done;";
    };
    auto f = coro();

    REQUIRE(sequence == "start;exec;done;");
    (void)await(std::move(f));
}

TEST_CASE("resume_on_generic_propagates_exception") {
    string sequence;
    auto exec = [&](auto&& task) -> auto {
        sequence += "exec;";
        task();
    };

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        try {
            (void)co_await resume_on(exec, throwing_awaitable{});
        } catch (const test_exception& e) {
            sequence += "catch;";
            REQUIRE(string(e.what()) == "generic resume_on throw");
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();

    REQUIRE(sequence == "start;exec;catch;");
    REQUIRE(f.get_ready() == 1);
}

TEST_CASE("resume_on_generic_suspend_propagates_exception") {
    test::cooperative_executor coop;
    string sequence;
    g_proxy_handle = nullptr;

    // Named lambda so the closure outlives the first suspend (avoids ASan stack-use-after-scope
    // from coroutine frame holding __closure that pointed at an IIFE temporary).
    auto coro = [&]() -> future<int> {
        sequence += "start;";
        try {
            (void)co_await resume_on(coop.executor(), suspend_throwing_awaitable{});
        } catch (const test_exception& e) {
            sequence += "catch;";
            REQUIRE(string(e.what()) == "generic resume_on suspend throw");
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(sequence == "start;catch;");
    REQUIRE(f.get_ready() == 1);
}

// Minimal repro variant: no [&] capture for sequence; use shared_ptr so coroutine doesn't hold
// stack ref.
TEST_CASE("resume_on_generic_suspend_propagates_exception_no_ref_capture") {
    test::cooperative_executor coop;
    auto sequence = std::make_shared<std::string>();
    g_proxy_handle = nullptr;

    auto coro = [coop_ptr = &coop, sequence]() -> future<int> {
        *sequence += "start;";
        try {
            (void)co_await resume_on(coop_ptr->executor(), suspend_throwing_awaitable{});
        } catch (const test_exception& e) {
            *sequence += "catch;";
            REQUIRE(string(e.what()) == "generic resume_on suspend throw");
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();

    REQUIRE(*sequence == "start;");
    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(*sequence == "start;catch;");
    REQUIRE(f.get_ready() == 1);
}

TEST_CASE("resume_on_generic_void_awaitable_suspend_path") {
    test::cooperative_executor coop;
    string sequence;
    g_proxy_handle = nullptr;

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        co_await resume_on(coop.executor(), manual_complete_void_awaitable{});
        sequence += "done;";
        co_return 11;
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(sequence == "start;done;");
    REQUIRE(await(std::move(f)) == 11);
}

TEST_CASE("resume_on_generic_non_controlled_suspend_path") {
    test::cooperative_executor coop;
    string sequence;
    g_proxy_handle = nullptr;

    auto run = [&]() -> detached_test_coro {
        sequence += "start;";
        int x = co_await resume_on(coop.executor(), manual_complete_awaitable{});
        sequence += "done:" + to_string(x) + ";";
    };

    run();
    REQUIRE(sequence == "start;");
    REQUIRE(g_proxy_handle);

    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(sequence == "start;done:7;");
}

TEST_CASE("resume_on_generic_non_controlled_ready_path") {
    string sequence;
    auto exec = [&](auto&& task) -> auto {
        sequence += "exec;";
        task();
    };

    auto run = [&]() -> detached_test_coro {
        sequence += "start;";
        int x = co_await resume_on(exec, ready_value_awaitable{5});
        sequence += "done:" + to_string(x) + ";";
    };

    run();
    REQUIRE(sequence == "start;exec;done:5;");
}

TEST_CASE("resume_on_generic_with_cancel") {
    // Cancellation: reset() drops the future and destroys the coroutine so it never completes.
    // Uses generic resume_on(executor, awaitable) with a suspending awaitable.
    test::cooperative_executor coop;
    string sequence;

    auto coro = [&]() -> future<void> {
        sequence += "start;";
        co_await resume_on(coop.executor(), manual_complete_awaitable{});
        sequence += "finish;";
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    f.reset();
    g_proxy_handle.resume();
    coop.execute_all();
    REQUIRE(sequence == "start;");
}

// --- cancelable(awaitable): resume_on(immediate_executor, …) + stlab::future only ---

TEST_CASE("cancelable_single_co_await_on_suspend_path") {
    test::cooperative_executor coop;
    g_proxy_handle = nullptr;
    g_co_await_invocation_count.store(0);

    auto coro = [&]() -> future<int> {
        int x = co_await cancelable(co_await_counting_awaitable{});
        co_return x;
    };
    auto f = coro();

    REQUIRE(g_proxy_handle);
    REQUIRE(g_co_await_invocation_count.load() == 1);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(await(std::move(f)) == 99);
    REQUIRE(g_co_await_invocation_count.load() == 1);
}

TEST_CASE("cancelable_completes_after_manual_resume") {
    test::cooperative_executor coop;
    g_proxy_handle = nullptr;

    auto coro = [&]() -> future<int> {
        int x = co_await cancelable(manual_complete_awaitable{});
        co_return x + 35;
    };
    auto f = coro();

    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(await(std::move(f)) == 42);
}

TEST_CASE("cancelable_ready_awaitable") {
    string sequence;

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        int x = co_await cancelable(ready_value_awaitable{99});
        sequence += "done;";
        co_return x;
    };
    auto f = coro();

    REQUIRE(sequence == "start;done;");
    REQUIRE(f.get_ready() == 99);
}

TEST_CASE("cancelable_direct_awaiter") {
    string sequence;

    auto coro = [&]() -> future<void> {
        sequence += "start;";
        co_await cancelable(std::suspend_never{});
        sequence += "done;";
    };
    auto f = coro();

    REQUIRE(sequence == "start;done;");
    (void)await(std::move(f));
}

TEST_CASE("cancelable_propagates_exception") {
    string sequence;

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        try {
            (void)co_await cancelable(throwing_awaitable{});
        } catch (const test_exception& e) {
            sequence += "catch;";
            REQUIRE(string(e.what()) == "generic resume_on throw");
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();

    REQUIRE(sequence == "start;catch;");
    REQUIRE(f.get_ready() == 1);
}

TEST_CASE("cancelable_suspend_propagates_exception") {
    test::cooperative_executor coop;
    string sequence;
    g_proxy_handle = nullptr;

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        try {
            (void)co_await cancelable(suspend_throwing_awaitable{});
        } catch (const test_exception& e) {
            sequence += "catch;";
            REQUIRE(string(e.what()) == "generic resume_on suspend throw");
            co_return 1;
        }
        co_return 0;
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(sequence == "start;catch;");
    REQUIRE(f.get_ready() == 1);
}

TEST_CASE("cancelable_void_awaitable_suspend_path") {
    test::cooperative_executor coop;
    string sequence;
    g_proxy_handle = nullptr;

    auto coro = [&]() -> future<int> {
        sequence += "start;";
        co_await cancelable(manual_complete_void_awaitable{});
        sequence += "done;";
        co_return 11;
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    REQUIRE(g_proxy_handle);
    g_proxy_handle.resume();
    coop.execute_all();

    REQUIRE(sequence == "start;done;");
    REQUIRE(await(std::move(f)) == 11);
}

TEST_CASE("cancelable_with_cancel") {
    test::cooperative_executor coop;
    string sequence;

    auto coro = [&]() -> future<void> {
        sequence += "start;";
        co_await cancelable(manual_complete_awaitable{});
        sequence += "finish;";
    };
    auto f = coro();

    REQUIRE(sequence == "start;");
    f.reset();
    g_proxy_handle.resume();
    coop.execute_all();
    REQUIRE(sequence == "start;");
}

// --- cancelable(): single shared owner suspends without scheduled resumption ---

TEST_CASE("cancelable_void_unique_suspends_without_resume") {
    g_proxy_handle = nullptr;
    string sequence;

    auto coro = [&]() -> future<void> {
        sequence += "before;";
        co_await manual_complete_awaitable{};
        sequence += "between;";
        co_await cancelable();
        sequence += "after;";
        co_return;
    };
    auto f = coro();

    REQUIRE(sequence == "before;");
    REQUIRE(g_proxy_handle);
    // Drop the consumer handle while suspended at the manual point.
    f.reset();
    g_proxy_handle.resume(); // resume

    REQUIRE(sequence == "before;between;");
}

TEST_CASE("cancelable_void_skips_suspend_when_future_is_shared") {
    g_proxy_handle = nullptr;
    string sequence;

    auto coro = [&]() -> future<void> {
        sequence += "before;";
        co_await manual_complete_awaitable{};
        sequence += "between;";
        co_await cancelable();
        sequence += "after;";
        co_return;
    };
    auto f = coro();
    auto g = f;

    REQUIRE(sequence == "before;");
    REQUIRE(g_proxy_handle);
    // Drop a consumer handle while suspended at the manual point.
    // will still continue execution because held by g.
    f.reset();
    g_proxy_handle.resume(); // resume

    REQUIRE(sequence == "before;between;after;");
}
