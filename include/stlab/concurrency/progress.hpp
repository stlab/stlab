/*
    Copyright 2015 Adobe
    Distributed under the Boost Software License, Version 1.0.
    (See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
*/

/**************************************************************************************************/

#ifndef STLAB_CONCURRENCY_PROGRESS_HPP
#define STLAB_CONCURRENCY_PROGRESS_HPP

/*! @file progress.hpp
 *  @brief Progress tracking wrapper for concurrent tasks.
 *
 *  @details
 *  Wrap callables with `progress_tracker::operator()` to count outstanding steps; optional
 *  callback receives `(steps, completed)` when tasks finish.
 */

#include <atomic>
#include <functional>
#include <memory>

namespace stlab {
// Keep helpers separate from the versioned stlab::detail namespace.
namespace progress_detail {

/** @defgroup stlab_concurrency_progress progress
 *  @ingroup stlab_concurrency
 *  @brief Progress tracking wrapper for concurrent tasks.
 *  @{
 */

class tracker_server {
    std::atomic_size_t _task_number = {0};
    std::atomic_size_t _done_tasks = {0};
    std::function<void(size_t, size_t)> _signal;

public:
    tracker_server() = default;
    tracker_server(std::function<void(size_t, size_t)> f) : _signal(std::move(f)) {}

    void task_done() {
        ++_done_tasks;
        if (_signal) {
            _signal(steps(), completed());
        }
    }

    void drop_task() { --_task_number; }

    void add_task() { ++_task_number; }

    auto steps() const -> size_t { return _task_number.load(); }

    auto completed() const -> size_t { return _done_tasks.load(); }
};

template <typename F>
struct tracker_client {
    F _f;
    mutable std::weak_ptr<tracker_server> _p;

    tracker_client() = default;
    tracker_client(const tracker_client& x) : _f(x._f), _p(x._p) {
        auto p = _p.lock();
        if (p) p->add_task();
    }

    /// Copies another tracked callable; self-assignment preserves registration.
    auto operator=(const tracker_client& x) -> tracker_client& {
        if (this == &x) return *this;
        _f = x._f;
        _p = x._p;
        auto p = _p.lock();
        if (p) p->add_task();
        return *this;
    }

    tracker_client(tracker_client&&) = default;
    auto operator=(tracker_client&&) -> tracker_client& = default;

    tracker_client(std::shared_ptr<tracker_server>& p, F&& f) : _f(std::move(f)), _p(p) {
        p->add_task();
    }

    ~tracker_client() {
        auto p = _p.lock();
        if (p) p->drop_task();
    }

    template <typename... Args>
    auto operator()(Args&&... args) const {
        auto r = _f(args...);
        auto p = _p.lock();
        if (p) p->task_done();
        return r;
    }
};

/** @} */

} // namespace progress_detail

/** @addtogroup stlab_concurrency_progress
 *  @{
 */

/// Tracks how many wrapped tasks are in flight and how many have completed.
class progress_tracker {
    std::shared_ptr<progress_detail::tracker_server> _tracker;

public:
    progress_tracker() : _tracker(std::make_shared<progress_detail::tracker_server>()) {}

    /// Constructs a tracker that invokes `f(steps(), completed())` when a wrapped task completes.
    progress_tracker(std::function<void(size_t, size_t)> f) :
        _tracker(std::make_shared<progress_detail::tracker_server>(std::move(f))) {}
    progress_tracker(const progress_tracker&) = default;
    auto operator=(const progress_tracker&) -> progress_tracker& = default;
    progress_tracker(progress_tracker&&) = default;
    auto operator=(progress_tracker&&) -> progress_tracker& = default;

    /// Returns a wrapper that counts this callable as one step until it returns.
    template <typename F>
    auto operator()(F&& f) {
        return progress_detail::tracker_client<F>(_tracker, std::forward<F>(f));
    }

    /// Number of tasks currently registered (in flight or not yet done).
    [[nodiscard]] auto steps() const -> size_t { return _tracker->steps(); }

    /// Number of wrapped tasks that have finished.
    [[nodiscard]] auto completed() const -> size_t { return _tracker->completed(); }
};

/** @} */

} // namespace stlab

#endif
