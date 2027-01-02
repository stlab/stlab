/*
    Copyright 2015 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

/**************************************************************************************************/

#ifndef STLAB_CONCURRENCY_SERIAL_QUEUE_HPP
#define STLAB_CONCURRENCY_SERIAL_QUEUE_HPP

/*! @file serial_queue.hpp
 *  @brief Serial executor and scheduling modes built on futures.
 *
 *  @details
 *  `serial_queue_t` wraps an underlying executor so tasks run one-at-a-time (or in queued batches,
 *  depending on `schedule_mode`). Use `executor()` for fire-and-forget work; use `operator()` to
 *  schedule via `async` and obtain a `future` for the result.
 */

/**************************************************************************************************/

#include <stlab/config.hpp>

#include <cstdint>
#include <deque>
#include <mutex>
#include <type_traits>
#include <utility>

#include <stlab/scope.hpp>

#ifndef STLAB_DISABLE_FUTURE_COROUTINES
#define STLAB_DISABLE_FUTURE_COROUTINES()
#endif

#include <stlab/concurrency/future.hpp>
#include <stlab/concurrency/task.hpp>

/**************************************************************************************************/

// Keep the inline namespace macros; https://github.com/llvm/llvm-project/issues/256222.
// Remove this suppression when macro-aware fixes preserve the version namespace.
// NOLINTNEXTLINE(modernize-concat-nested-namespaces)
namespace stlab {
STLAB_VERSION_NAMESPACE_BEGIN()

/** @defgroup stlab_concurrency_serial_queue serial_queue
 *  @ingroup stlab_concurrency
 *  @brief Serial executor and scheduling modes built on futures.
 *
 *  @details
 *  See `serial_queue.hpp` for `serial_queue_t` and `schedule_mode`.
 *  @{
 */

/**************************************************************************************************/

/// How the serial queue drains its task deque when kicked.
enum class schedule_mode : std::uint8_t {
    /// Run one task, then reschedule; fair interleaving with newly enqueued work.
    single,
    /// Swap out the entire queue and run it to completion before accepting the next batch.
    all
};

/**************************************************************************************************/

namespace detail {

/**************************************************************************************************/

class serial_instance_t : public std::enable_shared_from_this<serial_instance_t> {
    using executor_t = std::function<void(task<void() noexcept>&&)>;
    using queue_t = std::deque<task<void() noexcept>>;
    using lock_t = std::scoped_lock<std::mutex>;

    std::mutex _m;
    bool _running{false}; // mutex protects this
    queue_t _queue;       // mutex protects this
    executor_t _executor;
    void (serial_instance_t::*_kickstart)();

    static auto pop_front_unsafe(queue_t& q) {
        auto f = std::move(q.front());
        q.pop_front();
        return f;
    }

    auto empty() -> bool {
        bool empty{false};

        scope<lock_t>(_m, [&]() -> auto {
            empty = _queue.empty();

            if (empty) {
                _running = false;
            }
        });

        return empty;
    }

    void all() {
        queue_t local_queue;

        scope<lock_t>(_m, [&]() -> auto { std::swap(local_queue, _queue); });

        while (!local_queue.empty()) {
            pop_front_unsafe(local_queue)();
        }

        // Executor callbacks cannot propagate task or rescheduling failures.
        // NOLINTNEXTLINE(bugprone-exception-escape)
        if (!empty()) _executor([_this(shared_from_this())]() noexcept -> auto { _this->all(); });
    }

    void single() {
        task<void()> f;

        scope<lock_t>(_m, [&]() -> auto { f = pop_front_unsafe(_queue); });

        f();

        if (!empty())
            // Executor callbacks cannot propagate task or rescheduling failures.
            // NOLINTNEXTLINE(bugprone-exception-escape)
            _executor([_this(shared_from_this())]() noexcept -> auto { _this->single(); });
    }

    // The kickstart allows us to grab a pointer to either the single or all
    // routine at construction time. When it comes time to process the queue, we
    // call either via the abstracted _kickstart.
    void kickstart() { (this->*_kickstart)(); }

    static auto kickstarter(schedule_mode mode) {
        switch (mode) {
            case schedule_mode::single:
                return &serial_instance_t::single;
            case schedule_mode::all:
                return &serial_instance_t::all;
        }

        // silence some compilers...
        return &serial_instance_t::single;
    }

public:
    template <typename F>
    void enqueue(F&& f) {
        bool running(true);

        scope<lock_t>(_m, [&]() -> auto {
            _queue.emplace_back(std::forward<F>(f));

            // A trick to get the value of _running within the lock scope, but then
            // use it outside the scope, after the lock has been released. It also
            // sets running to true if it is not yet; two birds, one stone.
            std::swap(running, _running);
        });

        if (!running) {
            _executor([_this(shared_from_this())]() noexcept -> auto { _this->kickstart(); });
        }
    }

    serial_instance_t(executor_t executor, schedule_mode mode) :
        _executor(std::move(executor)), _kickstart(kickstarter(mode)) {}
};

/**************************************************************************************************/

} // namespace detail

/**************************************************************************************************/

/// Executor wrapper that runs enqueued tasks serially on top of `e`.
class serial_queue_t {
    std::shared_ptr<detail::serial_instance_t> _impl;

public:
    /// Constructs a serial queue using underlying executor `e` and drain mode `mode`.
    template <typename Executor>
    explicit serial_queue_t(Executor e, schedule_mode mode = schedule_mode::single) :
        _impl(std::make_shared<detail::serial_instance_t>(
            [_e = std::move(e)](auto&& f) -> auto { _e(std::forward<decltype(f)>(f)); }, mode)) {}

    /// Returns an executor that enqueues `void() noexcept` tasks on this queue.
    ///
    /// @details
    /// Like other executors, `operator()` returns `void` — tasks are not cancelable and no
    /// `future` carries their result. Suitable for fire-and-forget work on the serial context.
    [[nodiscard]] auto executor() const {
        return [_impl = _impl](auto&& f) -> void
                   requires(std::is_nothrow_invocable_v<decltype(f)>)
        { _impl->enqueue(std::forward<decltype(f)>(f)); };
    }

    /// Schedules `f(args...)` on this queue via `async` and returns the resulting `future`.
    ///
    /// @details
    /// Retain the returned `future` until the task completes; destroying it early cancels work
    /// that has not yet run.
    template <typename F, typename... Args>
    auto operator()(F&& f, Args&&... args) const {
        return async(executor(), std::forward<F>(f), std::forward<Args>(args)...);
    }
};

/**************************************************************************************************/

/** @} */

STLAB_VERSION_NAMESPACE_END()
} // namespace stlab

/**************************************************************************************************/

#endif

/**************************************************************************************************/
