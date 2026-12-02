/*
    PS4flix — the combined library grid's source scope (SRC-02) and the one-line
    notice that says why a merged library is not showing what its configuration
    promises (SRC-04).

    Pure: no Borealis, no provider, no network — tests/test_grid_source_filter.cpp.
*/

#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace aggregate {

/// Error text when a saved/filter scope names a source that has no library of
/// the requested kind. The UI uses the same constant to clear the scope and
/// retry unfiltered instead of leaving a permanent error page.
inline constexpr const char* kNoLibraryOfKind = "This source has no library of this kind";

/// Which saved source scope to use. `savedCatalogResolved` is false while THIS
/// source's own catalog has not resolved yet; another source resolving first is
/// not enough. In that state the saved id is kept if its source is still active,
/// so page 0 and page 1 cannot disagree about the scope. Once this source's
/// catalog is known, only a source that actually carries this kind survives;
/// everything else falls back to all.
inline std::string resolveSourceScope(const std::string& saved, bool savedCatalogResolved,
    const std::vector<std::string>& activeIds, const std::vector<std::string>& kindIds) {
    if (saved.empty()) return {};
    const auto has = [&saved](const std::vector<std::string>& ids) {
        return std::find(ids.begin(), ids.end(), saved) != ids.end();
    };
    if (!savedCatalogResolved) return has(activeIds) ? saved : std::string();
    return has(kindIds) ? saved : std::string();
}

/// Persistent stage label for a combined grid. A scoped grid says which source
/// it is showing without opening the Y dialog; falling back to all sources
/// passes an empty name and leaves no stale label behind.
inline std::string gridStageLabel(const std::string& stage, const std::string& sourceName) {
    return sourceName.empty() ? stage : stage + " · " + sourceName;
}

/// Index of the configured source with this stable AppServer id, or -1.
/// Ids, not list positions: a Sources reorder must not retarget a filter.
inline int sourceIndexById(const std::vector<std::string>& ids, const std::string& id) {
    if (id.empty()) return -1;
    auto it = std::find(ids.begin(), ids.end(), id);
    return it == ids.end() ? -1 : (int)(it - ids.begin());
}

/// Cache identity of one combined-grid window. The source filter is part of the
/// key: filtering must never serve the unfiltered merge (or another source's
/// rows) from the cache, which would silently undo the filter.
inline std::string gridCacheKey(const std::string& sectionId, const std::string& sortField, bool descending,
    bool unwatchedOnly, const std::string& genreId, int kind, const std::string& sourceId, size_t size) {
    return sectionId + "|" + sortField + (descending ? "|desc" : "|asc") + (unwatchedOnly ? "|unwatched" : "") + "|" +
           genreId + "|" + std::to_string(kind) + (sourceId.empty() ? "" : "|src:" + sourceId) + "|" +
           std::to_string(size);
}

/// One (source, library) task in a combined grid. `child` indexes the
/// preference-ordered children; `type` is the section kind ("movie"/"show").
struct GridSectionRef {
    int child = -1;
    std::string nativeKey;
    std::string type;
};

/// Tasks for a combined section of `kind` ("" = every kind), in input order.
inline std::vector<GridSectionRef> gridSectionsOfKind(
    const std::vector<GridSectionRef>& sections, const std::string& kind) {
    std::vector<GridSectionRef> out;
    out.reserve(sections.size());
    for (const auto& s : sections)
        if (kind.empty() || s.type == kind) out.push_back(s);
    return out;
}

/// Sources that actually carry a library of `kind`, as (stable id, display
/// label), in first-task order. Duplicate libraries on one server appear once.
/// `ids` and `names` are indexed by `GridSectionRef::child`; an empty name falls
/// back to the id, and an out-of-range child is skipped. The filter picker uses
/// this so it can never offer a source that has no such library.
inline std::vector<std::pair<std::string, std::string>> sourcesForKind(const std::vector<GridSectionRef>& sections,
    const std::string& kind, const std::vector<std::string>& ids, const std::vector<std::string>& names) {
    std::vector<int> seen;
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& task : gridSectionsOfKind(sections, kind)) {
        if (task.child < 0 || (size_t)task.child >= ids.size() || ids[(size_t)task.child].empty()) continue;
        if (std::find(seen.begin(), seen.end(), task.child) != seen.end()) continue;
        seen.push_back(task.child);
        const std::string& name =
            (size_t)task.child < names.size() ? names[(size_t)task.child] : std::string();
        out.emplace_back(ids[(size_t)task.child], name.empty() ? ids[(size_t)task.child] : name);
    }
    return out;
}

/// One source's outcome in a completed combined-grid window, before duplicate
/// libraries are folded together.
struct GridChildStatus {
    int child = -1;
    bool replied = false;
};

/// What one combined-grid load actually got from its sources.
struct GridReport {
    size_t asked = 0;                 // distinct sources carrying a library of this kind
    size_t answered = 0;              // distinct sources whose page arrived
    std::string showing;              // one contributing source's name ("" when none)
    std::vector<std::string> failed;  // asked sources that errored or timed out
};

/// Fold per-library task statuses into per-source counts. One server with two
/// movie libraries is one source, not two: without this, a two-source install
/// could say "2 of 3 sources" and a working library could look incomplete.
/// `names` is indexed by `child`; an out-of-range child gets a neutral label.
inline GridReport gridChildrenReport(
    const std::vector<GridChildStatus>& statuses, const std::vector<std::string>& names) {
    auto nameAt = [&names](int child) -> std::string {
        if (child >= 0 && (size_t)child < names.size() && !names[(size_t)child].empty()) return names[(size_t)child];
        return "source " + std::to_string(child);
    };
    std::vector<GridChildStatus> merged;
    for (const auto& s : statuses) {
        auto it = std::find_if(
            merged.begin(), merged.end(), [&](const GridChildStatus& m) { return m.child == s.child; });
        if (it == merged.end()) {
            merged.push_back(s);
        } else {
            it->replied = it->replied || s.replied;
        }
    }
    GridReport out;
    out.asked = merged.size();
    for (const auto& s : merged) {
        if (s.replied) {
            ++out.answered;
            if (out.showing.empty()) out.showing = nameAt(s.child);
        } else {
            // A requested source that never replied is a failure whether it
            // errored, timed out or its catalog never loaded: say so.
            out.failed.push_back(nameAt(s.child));
        }
    }
    return out;
}

/// Everything the notice needs: the grid's own report plus the configured
/// sources it never asked (switched off, or unusable without a URL/token).
struct SourceCoverage {
    size_t configured = 0;  // every source in Settings, switched on or off
    GridReport grid;
    std::vector<std::string> switchedOff;
    std::vector<std::string> unavailable;
};

namespace detail {

/// "NAS" / "NAS and Plex" / "3 sources" — short enough for the status bar.
inline std::string nameList(const std::vector<std::string>& names) {
    if (names.empty()) return {};
    if (names.size() == 1) return names.front();
    if (names.size() == 2) return names[0] + " and " + names[1];
    return std::to_string(names.size()) + " sources";
}

}  // namespace detail

/// The diagnostics line for a deliberately scoped grid whose selected source
/// did not answer. Empty when it answered (even with zero rows: an empty library
/// is a valid result) or when there is no scope to report.
inline std::string gridFilteredNote(const GridReport& r) {
    if (r.asked == 0 || r.answered > 0) return {};
    if (r.failed.empty()) return "The selected source did not answer";
    return detail::nameList(r.failed) + " did not answer";
}

/// The diagnostics line for a combined library that is not whole. Empty when
/// there is nothing honest to say: a single-source install, or every configured
/// source contributing.
///
/// The wording keeps a failure apart from a deliberate choice: "did not answer"
/// is a defect worth retrying, "switched off" is the household's decision.
inline std::string gridCoverageNote(const SourceCoverage& c) {
    if (c.configured <= 1) return {};
    if (c.grid.asked == 0 && c.grid.failed.empty() && c.switchedOff.empty() && c.unavailable.empty()) return {};
    if (c.grid.answered >= 2 && c.grid.failed.empty() && c.switchedOff.empty() && c.unavailable.empty()) return {};
    // One source carried this kind of library and nothing went wrong: the other
    // source simply has no movies/shows. That is not a partial load.
    if (c.grid.asked <= 1 && c.grid.failed.empty() && c.switchedOff.empty() && c.unavailable.empty()) return {};

    std::vector<std::string> reasons;
    if (!c.grid.failed.empty()) reasons.push_back(detail::nameList(c.grid.failed) + " did not answer");
    if (!c.switchedOff.empty()) {
        const bool one = c.switchedOff.size() == 1;
        reasons.push_back(detail::nameList(c.switchedOff) + (one ? " is switched off" : " are switched off"));
    }
    if (!c.unavailable.empty()) {
        const bool one = c.unavailable.size() == 1;
        reasons.push_back(detail::nameList(c.unavailable) + (one ? " is not usable" : " are not usable"));
    }

    std::string head;
    if (c.grid.answered == 0) {
        head = "No source is contributing";
    } else if (c.grid.answered == 1) {
        head = c.grid.showing.empty() ? "Only one source is contributing"
                                      : "Only " + c.grid.showing + " is contributing";
    } else {
        head = std::to_string(c.grid.answered) + " of " + std::to_string(c.grid.asked) + " sources are contributing";
    }

    if (reasons.empty()) return head;
    std::string out = head + ": ";
    for (size_t i = 0; i < reasons.size(); ++i) {
        if (i) out += "; ";
        out += reasons[i];
    }
    return out;
}

}  // namespace aggregate
