/*
    GMCA Cinema — pagination maths for a merged (multi-source) page.

    A combined section asks every source for `[0, start + size)` and merges what
    comes back. The sum of the sources' own totals is only an UPPER BOUND: dedupe
    can only remove rows, and a source that is offline contributes nothing at all.
    Reporting that upper bound as the total makes a grid keep requesting pages
    that can never exist, which is how a merged section turns into an endless
    spinner at the bottom of the list.

    The rule here:
      * every source answered with a full page -> we ran out of knowledge, the
        sum is the best honest bound;
      * at least one source ran out -> the merged count IS the total.

    Header-only, no borealis/curl (tests/test_aggregate_window.cpp).
*/

#pragma once

#include <cstddef>
#include <cstdint>

namespace aggregate {

/// Total to report for a merged page.
/// `exhausted` = every source returned fewer rows than requested.
inline long combinedTotal(bool exhausted, long upperBound, long merged) {
    if (exhausted) return merged < 0 ? 0 : merged;
    return upperBound < merged ? merged : upperBound;
}

/// True when `start` is past the last merged row: the caller should answer with
/// an empty page whose total is `merged`, never with the sum of the sources.
inline bool pastLastRow(size_t start, long merged) {
    return merged >= 0 && (int64_t)start >= (int64_t)merged;
}

/// How many rows to request from each source to fill `[start, start + size)`.
/// Capped: very deep pages would otherwise make every source re-send everything
/// it has (300 rows is already an expensive answer on the console).
inline size_t sourceWindow(size_t start, size_t size, size_t cap = 300) {
    const size_t want = start + size;
    return want > cap ? cap : want;
}

}  // namespace aggregate
