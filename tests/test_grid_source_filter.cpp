/*
    L0 — the combined grid's per-source filter and single-source notice.

    SRC-02/SRC-04 are UI-facing, but the rules that make them correct are pure:
      * a source is selected by its stable AppServer id, never by list position;
      * the filter is part of the grid cache key, so switching sources cannot
        reuse the unfiltered merge;
      * the notice distinguishes "did not answer" from "switched off", names the
        contributing source when only one is left, and stays silent on a
        single-source install or a complete load.
*/

#include <cstdio>
#include <string>
#include <vector>

#include "api/aggregate/grid.hpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        ++checks;                                                       \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                   \
        }                                                               \
    } while (0)

static bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

int main() {
    // ---- stable source selection -------------------------------------------
    {
        std::vector<std::string> ids{"srv-a", "srv-b", "srv-c"};
        CHECK(sourceIndexById(ids, "srv-a") == 0);
        CHECK(sourceIndexById(ids, "srv-c") == 2);
        CHECK(sourceIndexById(ids, "gone") == -1);
        CHECK(sourceIndexById(ids, "") == -1);
        // The whole point of source-keyed selection: reordering the list changes
        // the index, and the id still finds the same source.
        std::vector<std::string> reordered{"srv-c", "srv-a", "srv-b"};
        CHECK(sourceIndexById(reordered, "srv-a") == 1);
        CHECK(sourceIndexById(ids, "srv-b") == 1);
    }

    // ---- cache identity -----------------------------------------------------
    {
        const std::string all = gridCacheKey("agg:all:movie", "addedAt", true, false, "", 0, "", 60);
        CHECK(all == gridCacheKey("agg:all:movie", "addedAt", true, false, "", 0, "", 60));
        const std::string one = gridCacheKey("agg:all:movie", "addedAt", true, false, "", 0, "srv-b", 60);
        CHECK(one != all);
        CHECK(one != gridCacheKey("agg:all:movie", "addedAt", true, false, "", 0, "srv-a", 60));
        // Every other input still separates windows, as before.
        CHECK(all != gridCacheKey("agg:all:show", "addedAt", true, false, "", 0, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "titleSort", true, false, "", 0, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "addedAt", false, false, "", 0, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "addedAt", true, true, "", 0, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "addedAt", true, false, "genre-1", 0, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "addedAt", true, false, "", 1, "", 60));
        CHECK(all != gridCacheKey("agg:all:movie", "addedAt", true, false, "", 0, "", 120));
    }

    // ---- the notice ---------------------------------------------------------
    {
        SourceCoverage single;
        single.configured = 1;
        single.grid.asked = 1;
        single.grid.answered = 1;
        single.grid.showing = "Jellyfin";
        CHECK(gridCoverageNote(single).empty());  // a single-source install has no promise to break
    }
    {
        // Two configured sources, but only one has a library of this kind:
        // nothing is broken, so there is no notice.
        SourceCoverage oneKind;
        oneKind.configured = 2;
        oneKind.grid.asked = 1;
        oneKind.grid.answered = 1;
        oneKind.grid.showing = "Jellyfin";
        CHECK(gridCoverageNote(oneKind).empty());
    }
    {
        SourceCoverage whole;
        whole.configured = 2;
        whole.grid.asked = 2;
        whole.grid.answered = 2;
        whole.grid.showing = "Jellyfin";
        CHECK(gridCoverageNote(whole).empty());
    }
    {
        SourceCoverage partial;
        partial.configured = 2;
        partial.grid.asked = 2;
        partial.grid.answered = 1;
        partial.grid.showing = "Jellyfin";
        partial.grid.failed = {"Dead Server"};
        const std::string note = gridCoverageNote(partial);
        CHECK(has(note, "Only Jellyfin is contributing"));
        CHECK(has(note, "Dead Server did not answer"));
    }
    {
        SourceCoverage rejected;
        rejected.configured = 2;
        rejected.grid.asked = 2;
        rejected.grid.answered = 0;
        rejected.grid.failed = {"Dead Server"};
        const std::string note = gridCoverageNote(rejected);
        CHECK(has(note, "No source is contributing"));
        CHECK(has(note, "Dead Server did not answer"));
    }
    {
        SourceCoverage off;
        off.configured = 3;
        off.grid.asked = 1;
        off.grid.answered = 1;
        off.grid.showing = "Jellyfin";
        off.switchedOff = {"Living Room"};
        const std::string note = gridCoverageNote(off);
        CHECK(has(note, "Only Jellyfin is contributing"));
        CHECK(has(note, "Living Room is switched off"));
        CHECK(!has(note, "did not answer"));  // a deliberate choice is not a failure
    }
    {
        SourceCoverage unusable;
        unusable.configured = 2;
        unusable.grid.asked = 1;
        unusable.grid.answered = 1;
        unusable.grid.showing = "Jellyfin";
        unusable.unavailable = {"Stremio"};
        const std::string note = gridCoverageNote(unusable);
        CHECK(has(note, "Stremio is not usable"));
    }
    {
        SourceCoverage most;
        most.configured = 4;
        most.grid.asked = 3;
        most.grid.answered = 2;
        most.grid.showing = "Jellyfin";
        most.grid.failed = {"Dead Server"};
        const std::string note = gridCoverageNote(most);
        CHECK(has(note, "2 of 3 sources are contributing"));
        CHECK(has(note, "Dead Server did not answer"));
    }
    {
        SourceCoverage many;
        many.configured = 5;
        many.grid.asked = 4;
        many.grid.answered = 1;
        many.grid.showing = "Jellyfin";
        many.grid.failed = {"A", "B", "C"};
        const std::string note = gridCoverageNote(many);
        CHECK(has(note, "3 sources did not answer"));  // collapsed, not a paragraph
        CHECK(!has(note, "A did not answer"));
    }
    {
        SourceCoverage noneConfigured;
        noneConfigured.grid.failed = {"A"};
        CHECK(gridCoverageNote(noneConfigured).empty());
    }

    std::printf("test_grid_source_filter: %d checks passed\n", checks);
    return 0;
}
