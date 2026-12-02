/*
    L0 — the fan-out completion counter behind every unified-library load.

    The console hang on Home / Movies / Shows was a request lifetime defect: the
    counter that decides "every source answered" could be destroyed before any
    source answered, so the load never completed and never timed out either. These
    checks pin the properties that make that impossible, without a UI, a network
    or a console:

      * `done` runs exactly once, when the last child answers;
      * an expired deadline completes the load and reports how many were silent;
      * a late child after the deadline does not complete it a second time;
      * the object survives until the deadline fires even when the caller has
        already dropped its own reference (the actual bug).

    Build/run:
      g++ -std=gnu++17 -Wall -pthread -Iapp/include tests/test_aggregate_fanout.cpp -o /tmp/tf && /tmp/tf
*/

#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>

#include "api/aggregate/fanout.hpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

/// Runs the UI-thread side of a fan-out the way the backend does: callbacks are
/// posted from worker threads, so wait for the completion with a real deadline.
struct Outcome {
    std::atomic<int> doneCount{0};
    std::atomic<int> reportCount{0};
    Fanout::Report last{};
};

static void waitFor(Outcome& o, int count, int ms = 2000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (o.doneCount.load() < count && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
}

/// All sources answer: one completion, nothing reported as silent.
static int allAnswer() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(3, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    fan->arm(5000);  // must never fire

    auto a = fan->slot(), b = fan->slot(), c = fan->slot();
    a();
    CHECK(o.doneCount.load() == 0);  // two sources still silent
    b();
    CHECK(o.doneCount.load() == 0);
    c();
    waitFor(o, 1);

    CHECK(o.doneCount.load() == 1);
    CHECK(o.reportCount.load() == 1);
    CHECK(!o.last.timedOut);
    CHECK(o.last.answered == 3);
    CHECK(o.last.silent == 0);
    CHECK(fan->hasFired());
    return 0;
}

/// The deadline fires: the load still ends, and says how many never answered.
static int deadlineEndsIt() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(4, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    fan->arm(60);

    auto a = fan->slot();
    a();  // one source answered, three stay silent
    waitFor(o, 1);

    CHECK(o.doneCount.load() == 1);
    CHECK(o.reportCount.load() == 1);
    CHECK(o.last.timedOut);
    CHECK(o.last.silent == 3);
    CHECK(o.last.answered == 1);
    CHECK(o.last.total == 4);
    return 0;
}

/// A source that answers after the deadline must not complete the load again.
static int lateChildIsIgnored() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(2, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    fan->arm(40);
    auto late = fan->slot();
    auto other = fan->slot();
    other();
    waitFor(o, 1);
    CHECK(o.doneCount.load() == 1);
    CHECK(o.last.timedOut);

    late();  // arrives after the deadline
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK(o.doneCount.load() == 1);
    CHECK(o.reportCount.load() == 1);
    return 0;
}

/// The regression itself: the caller keeps no reference, so only the pending
/// child callback and the armed deadline keep the fan-out alive.
static int survivesOwnerGoingAway() {
    Outcome o;
    std::function<void()> pending;
    {
        auto fan = std::make_shared<Fanout>(2, [&o]() { ++o.doneCount; },
            [&o](const Fanout::Report& r) {
                ++o.reportCount;
                o.last = r;
            });
        fan->arm(60);
        pending = fan->slot();  // one callback held by a request in flight
        // the other slot is dropped on the floor, as a lost callback would be
    }  // the owner's shared_ptr is gone here — exactly the old failure

    waitFor(o, 1);
    CHECK(o.doneCount.load() == 1);
    CHECK(o.last.timedOut);
    CHECK(o.last.silent == 2);

    pending();  // the in-flight callback still works, and changes nothing
    CHECK(o.doneCount.load() == 1);
    return 0;
}

/// No deadline armed: the load completes only when every source answers.
static int noDeadlineStillCompletes() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(2, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    fan->arm(0);  // "no deadline"
    auto a = fan->slot(), b = fan->slot();
    a();
    b();
    waitFor(o, 1);
    CHECK(o.doneCount.load() == 1);
    CHECK(!o.last.timedOut);
    CHECK(o.last.answered == 2);
    return 0;
}

/// A child that calls back twice cannot make the counter report a completion
/// early, and cannot drive `remaining` negative.
static int doubleTickIsHarmless() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(2, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    fan->arm(5000);
    auto a = fan->slot(), b = fan->slot();
    a();
    a();  // duplicate callback for the same source
    CHECK(o.doneCount.load() == 0);
    CHECK(fan->remainingCount() == 1);
    b();
    waitFor(o, 1);
    CHECK(o.doneCount.load() == 1);
    CHECK(o.last.answered == 2);
    return 0;
}

/// No sources at all (every one switched off in Sources): the load completes
/// immediately with an empty report, not after a deadline nobody can cancel.
static int noChildrenCompletesAtOnce() {
    Outcome o;
    auto fan = std::make_shared<Fanout>(0, [&o]() { ++o.doneCount; },
        [&o](const Fanout::Report& r) {
            ++o.reportCount;
            o.last = r;
        });
    const auto start = std::chrono::steady_clock::now();
    fan->arm(5000);
    CHECK(o.doneCount.load() == 1);
    CHECK(o.reportCount.load() == 1);
    CHECK(!o.last.timedOut);
    CHECK(o.last.total == 0);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start)
                        .count();
    CHECK(ms < 500);
    // The deadline thread was never armed, so nothing fires later either.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(o.doneCount.load() == 1);
    return 0;
}

int main() {
    if (noChildrenCompletesAtOnce()) return 1;
    if (allAnswer()) return 1;
    if (deadlineEndsIt()) return 1;
    if (lateChildIsIgnored()) return 1;
    if (survivesOwnerGoingAway()) return 1;
    if (noDeadlineStillCompletes()) return 1;
    if (doubleTickIsHarmless()) return 1;
    std::printf("test_aggregate_fanout: %d checks passed\n", checks);
    return 0;
}
