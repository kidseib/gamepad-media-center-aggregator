/*
    L0 — the combined grid's per-source filter and single-source notice.

    SRC-02/SRC-04 are UI-facing, but the rules that make them correct are pure:
      * a source is selected by its stable AppServer id, never by list position;
      * the filter is part of the grid cache key, so switching sources cannot
        reuse the unfiltered merge;
      * the notice distinguishes "did not answer" from "switched off", names the
        contributing source when only one is left, and stays silent on a
        single-source install or a complete load;
      * a source with several libraries of one kind is still one source, so a
        two-server install can never report "2 of 3 sources".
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

    // ---- per-kind task selection -------------------------------------------
    {
        std::vector<GridSectionRef> sections{
            {0, "movies", "movie"}, {0, "4k", "movie"}, {0, "shows", "show"}, {1, "movies", "movie"}};
        const auto movies = gridSectionsOfKind(sections, "movie");
        CHECK(movies.size() == 3);  // two libraries on one server are two tasks
        CHECK(movies[0].nativeKey == "movies");
        CHECK(movies[1].nativeKey == "4k");
        CHECK(movies[2].child == 1);
        CHECK(gridSectionsOfKind(sections, "show").size() == 1);
        CHECK(gridSectionsOfKind(sections, "").size() == sections.size());
        CHECK(gridSectionsOfKind(sections, "artist").empty());

        // The picker's source list: one entry per server that has this kind,
        // even when that server has two libraries of it.
        const std::vector<std::string> ids{"srv-a", "srv-b"};
        const std::vector<std::string> names{"Jellyfin", "Plex"};
        const auto movieSources = sourcesForKind(sections, "movie", ids, names);
        CHECK(movieSources.size() == 2);
        CHECK(movieSources[0].first == "srv-a");
        CHECK(movieSources[1].first == "srv-b");
        CHECK(sourcesForKind(sections, "show", ids, names).size() == 1);
        CHECK(sourcesForKind(sections, "artist", ids, names).empty());
        // A configured source without a display name still gets a usable label.
        const auto fallback = sourcesForKind({{0, "movies", "movie"}}, "movie", {"srv-a"}, {std::string()});
        CHECK(fallback.size() == 1);
        CHECK(fallback[0].second == "srv-a");
    }

    // ---- visible scope label ------------------------------------------------
    {
        // Nothing is appended when the filter is all sources, so a fallback can
        // never leave the previous source name on the stage line.
        CHECK(gridStageLabel("Movies", "") == "Movies");
        CHECK(gridStageLabel("Movies", "Second Server") == "Movies · Second Server");
        CHECK(gridStageLabel("Movies", "").find("Server") == std::string::npos);
    }

    // ---- per-source coverage (not per-library) ------------------------------
    {
        const std::vector<std::string> names{"Jellyfin · NAS", "Plex · Home"};
        // Two movie libraries on one Jellyfin server plus one on Plex: two
        // sources, both contributing. This is the case that used to read
        // "2 of 3 sources are contributing" and could call a whole library
        // partial.
        const auto whole = gridChildrenReport({{0, true}, {0, true}, {1, true}}, names);
        CHECK(whole.asked == 2);
        CHECK(whole.answered == 2);
        CHECK(whole.showing == "Jellyfin · NAS");
        CHECK(whole.failed.empty());
        SourceCoverage wholeCov;
        wholeCov.configured = 2;
        wholeCov.grid = whole;
        CHECK(gridCoverageNote(wholeCov).empty());

        // The second server is dead: one of two sources, not one of three.
        const auto partial = gridChildrenReport({{0, true}, {0, true}, {1, false}}, names);
        CHECK(partial.asked == 2);
        CHECK(partial.answered == 1);
        CHECK(partial.failed.size() == 1);
        CHECK(partial.failed[0] == "Plex · Home");
        SourceCoverage partialCov;
        partialCov.configured = 2;
        partialCov.grid = partial;
        const std::string note = gridCoverageNote(partialCov);
        CHECK(has(note, "Only Jellyfin · NAS is contributing"));
        CHECK(has(note, "Plex · Home did not answer"));
        CHECK(!has(note, "2 of 3"));

        // One library answered, the other failed on the same server: the source
        // is still contributing, and the failure is not repeated per library.
        const auto mixed = gridChildrenReport({{0, true}, {0, false}, {1, false}}, names);
        CHECK(mixed.asked == 2);
        CHECK(mixed.answered == 1);
        CHECK(mixed.failed.size() == 1);

        // A catalog failure with no task at all (the /Views request died) must
        // still name that source once.
        const auto catalog = gridChildrenReport({{1, false}}, names);
        CHECK(catalog.asked == 1);
        CHECK(catalog.answered == 0);
        CHECK(catalog.failed.size() == 1);
        CHECK(catalog.failed[0] == "Plex · Home");

        // An out-of-range child gets a neutral label instead of reading past names.
        const auto outOfRange = gridChildrenReport({{7, false}}, names);
        CHECK(outOfRange.failed.size() == 1);
        CHECK(outOfRange.failed[0] == "source 7");
    }

    // ---- a saved scope across a live catalog rebuild ------------------------
    {
        const std::vector<std::string> active{"srv-a", "srv-b"};
        // Right after a Sources change the rebuilt backend has no catalogs yet:
        // keep the saved id while its source is still active, so page 0 and page
        // 1 use the same scope instead of switching to all sources.
        CHECK(resolveSourceScope("srv-a", false, active, {}) == "srv-a");
        // Another source answering first must not clear this one: the flag is
        // per saved source, not a global "some catalog arrived".
        CHECK(resolveSourceScope("srv-b", false, active, {"srv-a"}) == "srv-b");
        CHECK(resolveSourceScope("gone", false, active, {}).empty());
        // Once this source's catalog is known, a source without the kind falls
        // back to all sources.
        CHECK(resolveSourceScope("srv-b", true, active, {"srv-a"}).empty());
        CHECK(resolveSourceScope("srv-a", true, active, {"srv-a", "srv-b"}) == "srv-a");
        CHECK(resolveSourceScope("", true, active, active).empty());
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

    // ---- a scoped grid whose selected source died --------------------------
    {
        GridReport noScope;
        CHECK(gridFilteredNote(noScope).empty());
        // The source answered with zero rows: that is a valid empty library, not
        // a failure, and must not produce a warning.
        GridReport emptyLibrary;
        emptyLibrary.asked = 1;
        emptyLibrary.answered = 1;
        emptyLibrary.showing = "Jellyfin · NAS";
        CHECK(gridFilteredNote(emptyLibrary).empty());
        GridReport dead;
        dead.asked = 1;
        dead.answered = 0;
        dead.failed = {"Jellyfin · NAS"};
        CHECK(gridFilteredNote(dead) == "Jellyfin · NAS did not answer");
        GridReport silent;
        silent.asked = 1;
        CHECK(has(gridFilteredNote(silent), "selected source"));
    }

    std::printf("test_grid_source_filter: %d checks passed\n", checks);
    return 0;
}
