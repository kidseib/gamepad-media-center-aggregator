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

/// What one combined-grid load actually got from its sources.
struct GridReport {
    size_t asked = 0;                 // sources carrying a library of this kind
    size_t answered = 0;              // sources whose page arrived
    std::string showing;              // one contributing source's name ("" when none)
    std::vector<std::string> failed;  // asked sources that errored or timed out
};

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
