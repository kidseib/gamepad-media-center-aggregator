/*
    L0 — pagination maths for merged (multi-source) pages.

    Proves the two rules the merged grid depends on:
      * a finished merge reports its real size, so the grid stops asking for
        pages that cannot exist (the console's endless spinner);
      * an unfinished merge never reports less than it already merged, and
        never hides the sources' upper bound.

    Build/run:
      g++ -std=gnu++17 -Wall -Iapp/include tests/test_aggregate_window.cpp -o /tmp/tw && /tmp/tw
*/

#include <cassert>
#include <cstdio>

#include "api/aggregate/window.hpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                            \
    do {                                                       \
        ++checks;                                              \
        if (!(cond)) {                                         \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                          \
        }                                                      \
    } while (0)

int main() {
    // Every source ran out: the merged count is the truth, whatever the sum said.
    CHECK(combinedTotal(true, 900, 41) == 41);
    // Same, and the sum was smaller than what we merged (dedupe cannot grow it,
    // but a source may have lied about its total): never report less than shows.
    CHECK(combinedTotal(true, 10, 41) == 41);
    // Nobody answered: an empty merge is 0, not a phantom library.
    CHECK(combinedTotal(true, 0, 0) == 0);
    // At least one source is still sending full pages: report the upper bound so
    // the grid keeps paging.
    CHECK(combinedTotal(false, 420, 120) == 420);
    // A source reported a smaller total than what we merged: keep the merged size.
    CHECK(combinedTotal(false, 100, 120) == 120);

    // Past the end: the caller answers an empty page instead of another request.
    CHECK(pastLastRow(0, 0));
    CHECK(!pastLastRow(0, 1));
    CHECK(pastLastRow(60, 60));
    CHECK(!pastLastRow(59, 60));
    CHECK(!pastLastRow(0, -1));  // unknown size: never claim the end

    // Deep pages are capped: every source is asked for the same bounded window.
    CHECK(sourceWindow(0, 60) == 60);
    CHECK(sourceWindow(60, 60) == 120);
    CHECK(sourceWindow(240, 60) == 300);
    CHECK(sourceWindow(600, 60) == 300);

    std::printf("test_aggregate_window: %d checks passed\n", checks);
    return 0;
}
