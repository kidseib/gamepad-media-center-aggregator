/*
    PS4flix — a loader that always ends.

    Hardware feedback (2.1.0, 2.2.0) is that Home, Movies and Shows can sit on a
    loading state forever. The backend has deadlines of its own, but a view that
    only hides its spinner inside a success/error callback stays spinning if that
    callback is ever dropped (a child backend that never answers, an async guard
    that released early, a request lost in the pool). The user then has no way to
    tell a slow library from a frozen app.

    This watchdog is the last line of defence, owned by the VIEW: when it fires on
    the UI thread it ends the loading state and reports the stage that stalled,
    so browsing degrades to "partial results + a visible message" instead of an
    endless spinner. It is one-shot and cancellable; destructor cancels.

    Header-only, no new dependency: brls::delay/cancelDelay already exist.
*/

#pragma once

#include <atomic>
#include <functional>
#include <memory>

#include <borealis/core/logger.hpp>
#include <borealis/core/thread.hpp>

namespace ui {

class LoadWatchdog {
public:
    /// Arms a deadline. `onStall` runs once, on the UI thread, if `disarm()` has
    /// not been called by then. A second arm replaces the first.
    void arm(int ms, std::function<void()> onStall) {
        disarm();
        auto state = std::make_shared<State>();
        state->onStall = std::move(onStall);
        state_ = state;
        const size_t id = brls::delay(ms, [state]() {
            if (state->cancelled.load()) return;
            state->fired.store(true);
            if (state->onStall) state->onStall();
        });
        state->timerId.store(id);
    }

    /// The load finished (success, error or cancellation): forget the deadline.
    void disarm() {
        if (!state_) return;
        state_->cancelled.store(true);
        const size_t id = state_->timerId.load();
        if (id != 0) brls::cancelDelay(id);
        state_.reset();
    }

    bool stalled() const { return state_ && state_->fired.load(); }

    ~LoadWatchdog() { disarm(); }

private:
    struct State {
        std::atomic<bool> cancelled{false};
        std::atomic<bool> fired{false};
        std::atomic<size_t> timerId{0};
        std::function<void()> onStall;
    };
    std::shared_ptr<State> state_;
};

}  // namespace ui
