/*
    PS4flix — source-qualified playback routes.

    A merged row loses which server each of its files came from, so playback was
    routed by the file path alone (`routes[partKey]`). Two authorized servers that
    keep their libraries in the same layout (a very common household setup: the same
    NAS mount, `/media/Movies/Arrival.mkv` on both) then collided — the last row
    merged overwrote the first, and clicking a film could ask the *other* server for
    a path only it does not serve. The result was a 401/404 on play, or worse, a
    different server's file.

    Here a route is keyed by `(part path, source)`: the path says where the file
    is *on that source*, the source says whose server, credentials and session to
    use. A caller that knows which row was clicked passes that source as the
    preference; a caller that does not gets an answer only when the path is
    unambiguous. Ambiguity is never resolved by picking a server silently.

    Pure data + lookup: no borealis, no network, so `tests/test_playback_route.cpp`
    can hold the collision rules. The owner (`AggregatedBackend`) keeps the lock.
*/

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace aggregate {

/// Where one file lives: the configured source and the item id it uses for it.
struct SourceRoute {
    int child = 0;
    std::string itemId;
};

class RouteTable {
public:
    /// Records that `partKey` is served by `child` for `itemId`. The same path on
    /// another source is kept beside it, not over it.
    void remember(const std::string& partKey, int child, const std::string& itemId) {
        if (partKey.empty()) return;
        if (routes_.size() > kMaxRoutes) routes_.clear();
        auto& owners = routes_[partKey];
        for (auto& r : owners) {
            if (r.child != child) continue;
            r.itemId = itemId;  // same source: refresh the item it belongs to
            return;
        }
        owners.push_back(SourceRoute{child, itemId});
    }

    /// The route for `partKey` belonging to `prefer`, or the only one when the
    /// path is unambiguous. `prefer < 0` means the caller has no hint.
    std::optional<SourceRoute> find(const std::string& partKey, int prefer) const {
        auto owners = ownersOf(partKey);
        if (owners.empty()) return std::nullopt;
        if (prefer >= 0) {
            for (const auto& r : owners)
                if (r.child == prefer) return r;
        }
        if (owners.size() == 1) return owners.front();
        return std::nullopt;  // ambiguous: the caller must decide, never guess
    }

    /// The route when exactly one source serves this path.
    std::optional<SourceRoute> only(const std::string& partKey) const { return find(partKey, -1); }

    /// The source to use for `partKey` when there are `childCount` sources: the
    /// hint when it names a configured source (the clicked row is authoritative,
    /// and this table is only a bounded cache), else a source that actually
    /// serves the path, else the preferred source.
    int childFor(const std::string& partKey, int hint, int childCount) const {
        const int fallback = (hint >= 0 && hint < childCount) ? hint : 0;
        auto owners = ownersOf(partKey);
        // No entry: the hint is all we know, and the clicked row's source is
        // authoritative (the table is a bounded cache that clears itself).
        if (owners.empty()) return fallback;
        for (const auto& r : owners)
            if (r.child == fallback) return fallback;
        // The path is known but not on the hinted source: a fallback key chosen
        // from another row, or a stale id. Use a source that actually serves it.
        SourceRoute best = owners.front();
        for (const auto& r : owners)
            if (r.child < best.child) best = r;
        return best.child;
    }

    /// The preferred source that serves this path, for a caller with no row
    /// behind it (an offline-cache id): the first source that actually serves
    /// the path, never a server that may never have had the file.
    std::optional<SourceRoute> firstOwner(const std::string& partKey) const {
        auto owners = ownersOf(partKey);
        if (owners.empty()) return std::nullopt;
        SourceRoute best = owners.front();
        for (const auto& r : owners)
            if (r.child < best.child) best = r;
        return best;
    }

    /// How many sources serve this path (2+ is the collision this table exists for).
    int owners(const std::string& partKey) const { return (int)ownersOf(partKey).size(); }

    size_t size() const { return routes_.size(); }
    void clear() { routes_.clear(); }

private:
    std::vector<SourceRoute> ownersOf(const std::string& partKey) const {
        auto it = routes_.find(partKey);
        if (it == routes_.end()) return {};
        return it->second;
    }

    static constexpr size_t kMaxRoutes = 8192;
    std::map<std::string, std::vector<SourceRoute>> routes_;
};

}  // namespace aggregate
