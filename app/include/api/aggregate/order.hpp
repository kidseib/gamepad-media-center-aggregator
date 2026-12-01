/*
    GMCA Cinema — which source goes first.

    Every piece of the unified library is built by visiting sources in this
    order, so the row the user sees and the source an automatic pick takes both
    default to the library they actually own (Jellyfin), with Stremio last: a
    Stremio stream of a title already on the NAS is the fallback, never the
    default. Playback stays fully manual — the order only decides what is shown
    first and what autoplay/preferred picks.

    `preferredTypes` mirrors the Settings ▸ Aggregation ▸ Source order value;
    `preferredIds` lets a specific server be pinned ahead of its kind (a user
    with two Jellyfin servers can put the fast one first).

    Header-only, no borealis/curl (tests/test_aggregate_order.cpp).
*/

#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace aggregate {

/// Default provider preference: owned library first, add-on catalog last.
inline std::vector<std::string> defaultPreference() { return {"jellyfin", "emby", "plex", "stremio"}; }

/// Rank of a source type inside `preferred` (lower is earlier). Unknown types go
/// after every listed one but keep their relative order.
inline int rankOf(const std::string& type, const std::vector<std::string>& preferred) {
    for (size_t i = 0; i < preferred.size(); ++i)
        if (preferred[i] == type) return (int)i;
    return (int)preferred.size();
}

/// Indexes of `types` sorted by preference (stable: equal ranks keep their
/// input order). `ids` may be empty; when it is not, `preferredIds` entries are
/// pinned to the front in their listed order.
inline std::vector<size_t> sourceOrder(const std::vector<std::string>& types, const std::vector<std::string>& preferred,
    const std::vector<std::string>& ids = {}, const std::vector<std::string>& preferredIds = {}) {
    std::vector<size_t> order(types.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const std::string& ta = types[a];
        const std::string& tb = types[b];
        const int ra = rankOf(ta, preferred);
        const int rb = rankOf(tb, preferred);
        if (ra != rb) return ra < rb;
        if (a < ids.size() && b < ids.size() && !preferredIds.empty()) {
            auto pin = [&preferredIds](const std::string& id) {
                auto it = std::find(preferredIds.begin(), preferredIds.end(), id);
                return it == preferredIds.end() ? (long)preferredIds.size() : (long)(it - preferredIds.begin());
            };
            const long pa = pin(ids[a]);
            const long pb = pin(ids[b]);
            if (pa != pb) return pa < pb;
        }
        return false;  // keep input order
    });
    return order;
}

}  // namespace aggregate
