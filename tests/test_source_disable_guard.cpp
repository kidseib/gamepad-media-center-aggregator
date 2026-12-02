/*
    L0 — the Sources disable guard, without a screenshot or a network.

    Y on a row must not leave a dead-only library:
      * no other enabled source -> LastSourceOn;
      * Connected/Probing/Unknown row with no other Connected source ->
        LastConnected;
      * Error row with another enabled source -> Allow (it already failed);
      * Connected row with another Connected source -> Allow.

    Run:
      g++ -std=gnu++17 -Wall -pthread -Iapp/include tests/test_source_disable_guard.cpp -o /tmp/tg && /tmp/tg
*/

#include <cstdio>
#include <string>
#include <vector>

#include "api/source_guard.hpp"

using source_guard::Verdict;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static SourceStatus row(SourceStatus::State state, bool enabled = true) {
    SourceStatus s;
    s.id = "s";
    s.enabled = enabled;
    s.state = state;
    s.usable = true;
    return s;
}

int main() {
    // One enabled Connected row: nothing else would remain.
    CHECK(source_guard::evaluate({row(SourceStatus::State::Connected)}, 0) == Verdict::LastSourceOn);

    // Any enabled row with no sibling is the last thing that could come back.
    CHECK(source_guard::evaluate({row(SourceStatus::State::Error)}, 0) == Verdict::LastSourceOn);
    CHECK(source_guard::evaluate({row(SourceStatus::State::Probing)}, 0) == Verdict::LastSourceOn);
    CHECK(source_guard::evaluate({row(SourceStatus::State::Unknown)}, 0) == Verdict::LastSourceOn);
    CHECK(source_guard::evaluate({row(SourceStatus::State::Disabled, false)}, 0) == Verdict::Allow);

    // Connected + Connected: safe to remove either.
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Connected),
            row(SourceStatus::State::Connected),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::Allow);
        CHECK(source_guard::evaluate(s, 1) == Verdict::Allow);
    }

    // The row being removed is excluded: a Connected row with only a disabled
    // Connected sibling is the last source on, not merely the last connected.
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Connected),
            row(SourceStatus::State::Connected, false),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::LastSourceOn);
    }

    // A connected row with a sibling that is on but not connected is still the
    // last working one; the other source is not a fallback until it answers.
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Connected),
            row(SourceStatus::State::Error),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::LastConnected);
    }

    // Probing and Unknown may become the working source; protect them too.
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Probing),
            row(SourceStatus::State::Error),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::LastConnected);
    }
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Unknown),
            row(SourceStatus::State::Error),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::LastConnected);
    }

    // An Error row is not a live fallback: remove it while another enabled
    // source remains, even if that other source is also Error/Unknown.
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Error),
            row(SourceStatus::State::Error),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::Allow);
    }
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Error),
            row(SourceStatus::State::Unknown),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::Allow);
    }
    {
        std::vector<SourceStatus> s{
            row(SourceStatus::State::Error),
            row(SourceStatus::State::Connected),
        };
        CHECK(source_guard::evaluate(s, 0) == Verdict::Allow);
    }

    // The disabled row is not toggled by this decision; out-of-range indexes
    // cannot disable anything.
    {
        std::vector<SourceStatus> s{row(SourceStatus::State::Disabled, false)};
        CHECK(source_guard::evaluate(s, 0) == Verdict::Allow);
        CHECK(source_guard::evaluate(s, 1) == Verdict::Allow);
    }

    std::printf("test_source_disable_guard: %d checks passed\n", checks);
    return 0;
}
