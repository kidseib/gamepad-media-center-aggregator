/*
    PS4flix — the completion counter every unified-library fan-out is built on.

    A fan-out asks N sources the same question and must deliver exactly one
    answer: either every source called back, or a deadline expired with some of
    them silent. Getting that wrong is the defect class behind "Home / Movies /
    Shows spin forever": a counter that outlives its owner (no callback can ever
    tick it), or a deadline that dies with the calling method, leaves the caller
    waiting for a result nobody will produce.

    Two rules are load-bearing and are what `tests/test_aggregate_fanout.cpp`
    pins down:

      * `done` runs exactly once, from whichever thread finishes last, even when
        a child both ticks and is still being counted by an expired deadline;
      * the deadline thread holds a strong reference, so the object stays alive
        until it fires or every child answers — a detached deadline that
        captured a weak reference would simply never run.

    Deliberately free of borealis and of logging: `report` is injected, so the
    owner decides whether the outcome is a log line, a toast or nothing, and the
    logic stays testable on any host.
*/

#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

namespace aggregate {

class Fanout : public std::enable_shared_from_this<Fanout> {
public:
    using Clock = std::chrono::steady_clock;

    /// What happened, for the owner's log line and on-screen diagnostics.
    struct Report {
        int answered = 0;    ///< sources that called back (success or error)
        int total = 0;       ///< sources asked
        int silent = 0;      ///< sources that never called back before the deadline
        long long ms = 0;    ///< wall time since construction
        bool timedOut = false;
    };

    /// `n` children are expected; `done` delivers the result exactly once.
    /// `report` (optional) is called immediately before `done`, on the same
    /// thread, with the outcome.
    Fanout(int n, std::function<void()> done, std::function<void(const Report&)> report = {})
        : remaining(n), total(n), done(std::move(done)), report(std::move(report)) {}

    /// A per-child completion callback: call it on success AND on error.
    ///
    /// The closure keeps the fan-out alive. It used to hold a weak reference,
    /// and nothing else owned the object: the calling method returned, the
    /// counter was destroyed, no child callback could tick it and the armed
    /// deadline lost its lock. One configured source never took this path, which
    /// is why it only ever hung the unified library.
    std::function<void()> slot() {
        std::shared_ptr<Fanout> self = shared_from_this();
        // Each slot completes at most once: a backend that fires both its success
        // and its error callback for the same request would otherwise finish the
        // load early and hide the sources still in flight.
        auto once = std::make_shared<std::atomic<bool>>(false);
        return [self, once]() {
            if (once->exchange(true)) return;
            self->tick();
        };
    }

    /// Arm the deadline. A non-positive value means "no deadline".
    /// With no children (every source switched off) there is nothing to wait for:
    /// complete at once, so an empty unified library renders immediately instead
    /// of spinning until a deadline that no child could ever cancel.
    void arm(int ms) {
        if (total <= 0) {
            Report r;
            r.total = 0;
            r.answered = 0;
            r.silent = 0;
            r.timedOut = false;
            complete(r);
            return;
        }
        if (ms <= 0) return;
        // Strong, for the same reason as slot(): the deadline must be able to
        // fire when no child ever answers and the caller has already returned.
        std::shared_ptr<Fanout> self = shared_from_this();
        std::thread([self, ms]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            Report r;
            bool fire = false;
            {
                std::lock_guard<std::mutex> lock(self->m);
                if (!self->fired) {
                    self->fired = true;
                    fire = true;
                    r.timedOut = true;
                    r.silent = self->remaining > 0 ? self->remaining : 0;
                    r.total = self->total;
                    r.answered = self->total - r.silent;
                    r.ms = self->elapsedLocked();
                }
            }
            if (fire) self->complete(r);
        }).detach();
    }

    bool hasFired() const {
        std::lock_guard<std::mutex> lock(m);
        return fired;
    }

    /// Sources that have not called back yet.
    int remainingCount() const {
        std::lock_guard<std::mutex> lock(m);
        return remaining > 0 ? remaining : 0;
    }

private:
    void tick() {
        Report r;
        bool fire = false;
        {
            std::lock_guard<std::mutex> lock(m);
            if (remaining > 0) --remaining;
            if (!fired && remaining <= 0) {
                fired = true;
                fire = true;
                r.timedOut = false;
                r.answered = total;
                r.total = total;
                r.ms = elapsedLocked();
            }
        }
        if (fire) complete(r);
    }

    void complete(const Report& r) {
        if (report) report(r);
        if (done) done();
    }

    long long elapsedLocked() const {
        return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
    }

    mutable std::mutex m;
    int remaining;
    int total;
    bool fired = false;
    std::function<void()> done;
    std::function<void(const Report&)> report;
    const Clock::time_point started = Clock::now();
};

}  // namespace aggregate
