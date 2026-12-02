/*
    GMCA Cinema — the unified library: every configured source, browsed at once.

    This is a media::Backend like any other, so the whole existing UI (Home,
    Movies, Shows, Continue Watching, search, detail pages, player) talks to it
    unchanged. Underneath it owns ONE child backend per configured source —
    every Jellyfin/Emby server, the Plex connection and every Stremio account —
    and:

      * fans each request out to all of them at once, each under its own
        media::ScopedSource binding, with an independent deadline: a source that
        is offline, slow or broken contributes nothing and never blocks the row
        (partial results are delivered the moment every source answered, or when
        the deadline expires, whichever comes first);
      * merges what comes back into one row per title (api/aggregate/match.hpp,
        merge.hpp), so a film on Jellyfin and Stremio appears once with both
        playback sources, the preferred source's artwork and wording;
      * keeps every source's own sections browsable, plus combined "All movies"
        and "All shows" sections, so nothing that worked before is lost;
      * routes every follow-up call (detail, seasons, episodes, playback,
        progress) back to the source that owns the item, through the opaque
        "agg:s<source id>:<native id>" item id. The source is named by its
        stable AppServer id, so a Sources reorder never retargets a saved id;
        old "agg:<index>:…" ids decode through the frozen startup baseline.

    Item ids of rows the aggregator did NOT produce (offline cache, an old
    screenshots' saved link) carry no prefix and route to the preferred source,
    exactly as a single-source install would.

    Ordering: children are built in preference order (Settings ▸ Aggregation ▸
    Source order, Jellyfin first and Stremio last by default), and merging visits
    them in that order — so the preferred source owns the row, and automatic
    picks (next episode, autoplay) take its file. Manual source selection stays:
    every provider's rows are on the title's source list, labelled by provider.
*/

#pragma once

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <api/aggregate/identity.hpp>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "api/aggregate/binding.hpp"
#include "api/aggregate/grid.hpp"
#include "api/aggregate/route_table.hpp"
#include "api/aggregate/fanout.hpp"
#include "cinema/profile_policy.hpp"
#include "api/backend.hpp"

namespace aggregate {

/// One configured source, as the aggregator needs it (derived from AppServer).
struct Source {
    media::BackendType type = media::BackendType::Plex;
    std::string id;
    std::string name;
    std::string url;
    std::string token;
    std::string userId;
    std::vector<std::string> addons;
    /// Position this source had in the old index-based id format, frozen in
    /// "cinema_source_id_baseline" (-1 when it did not exist then). Old ids
    /// decode through this instead of today's order, so a reorder cannot
    /// retarget them.
    int legacyIndex = -1;
};

/// Identity of the source behind one playback row: which child, and the item id
/// that child knows it by. Built while merging, consumed by resolvePlayback().
/// The same value the route table stores, so one path cannot carry two truths.
using Route = SourceRoute;

class AggregatedBackend : public media::Backend {
public:
    /// `sources` must already be in preference order (aggregate/order.hpp).
    /// `deadlineMs` bounds how long a row waits for slow sources.
    explicit AggregatedBackend(std::vector<Source> sources, int deadlineMs = 8000);
#ifdef AGGREGATE_L0_TEST
    /// Test build: children are supplied by the test so the real routing code can
    /// run without constructing provider backends or touching the network.
    AggregatedBackend(std::vector<Source> sources, std::vector<std::unique_ptr<media::Backend>> injected,
        int deadlineMs = 0);
    void seedRouteForTest(const std::string& partKey, int child, const std::string& nativeItemId) {
        routes.remember(partKey, child, nativeItemId);
    }
#endif
    ~AggregatedBackend() override;

    media::BackendType type() const override { return primaryType(); }
    const media::Capabilities& caps() const override;

    // ---- navigation ----------------------------------------------------------
    void listSections(media::Then<media::Container<media::Section>> then, media::OnError error) override;
    std::vector<std::pair<std::string, std::string>> sectionTabs(const std::string& sectionId) override;
    void getHomeHubs(int count, bool excludeContinueWatching, media::Then<media::Container<media::Hub>> then,
        media::OnError error) override;
    void getHomeHubsProgressive(int count, bool excludeContinueWatching, media::Then<media::Container<media::Hub>> preview,
        media::Then<media::Container<media::Hub>> then, media::OnError error) override;
    void getSectionHubs(const std::string& sectionId, int count, media::Then<media::Container<media::Hub>> then,
        media::OnError error) override;
    void getContinueWatching(int count, media::Then<media::Container<media::Hub>> then, media::OnError error) override;
    void getLibraryGrid(const std::string& sectionId, const media::GridQuery& q, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getCollectionChildren(const std::string& collectionId, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getHubPage(const std::string& hubKey, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getItemDetail(const std::string& id, bool full, media::Then<media::Item> then, media::OnError error) override;
    media::Section sectionOfSync(const std::string& id) override;
    std::optional<media::Item> getItemDetailSync(const std::string& id) override;
    std::vector<media::Item> getChildrenSync(const std::string& id) override;
    void getChildren(
        const std::string& id, media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getArtistAlbums(
        const std::string& artistId, media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getArtistTracks(
        const std::string& artistId, media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getAllEpisodes(const std::string& showId, bool includeStreams,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    const std::vector<media::Item>* keptEpisodes(const std::string& showId) const override;
    void getNextUp(
        const std::string& showId, std::function<void(media::Item, bool)> then, media::OnError error) override;
    void getExtras(const std::string& id, media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getRelated(
        const std::string& id, int count, media::Then<media::Container<media::Hub>> then, media::OnError error) override;
    void getPersonMedia(const std::string& personId, int count, media::Then<media::Container<media::Item>> then,
        media::OnError error) override;
    void search(const std::string& query, media::MediaKind kind, int limit,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getRecentlyAdded(
        size_t start, size_t size, media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getGenres(const std::string& sectionId, media::MediaKind kind,
        media::Then<media::Container<media::Section>> then, media::OnError error) override;
    void getCollections(const std::string& sectionId, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getPlaylists(size_t start, size_t size, media::Then<media::Container<media::Item>> then,
        media::OnError error) override;
    void getPlaylistItems(const std::string& playlistId, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;

    // ---- item actions --------------------------------------------------------
    void markWatched(const std::string& id) override;
    void markUnwatched(const std::string& id) override;
    void clearProgress(const std::string& id) override;

    // ---- playback ------------------------------------------------------------
    media::PlaybackSource resolvePlayback(
        const media::Item& item, const media::Media& version, const media::PlaybackOptions& opts) override;
    std::string subtitleSidecarUrl(const std::string& streamKey) const override;
    void getSubtitles(const media::Item& item, media::Then<std::vector<media::Stream>> then,
        media::OnError error) override;
    std::string subtitleMenuHint() const override;
    void reportProgress(const std::string& id, media::PlayState state, int64_t posMs, int64_t durMs,
        const std::string& sessionId) override;

    // ---- url helpers ---------------------------------------------------------
    std::string imageUrl(const std::string& path, int width = 0, int height = 0) const override;
    std::string imageUrlExternal(const std::string& absoluteUrl, int width, int height) const override;
    std::string downloadUrl(const std::string& partKey) const override;
    int sourceOf(const std::string& itemOrPartKey) const override;
    std::string downloadUrlFor(const std::string& partKey, int child) const override;
    HTTP::Header authHeaders() const override;
    /// Credentials of the source owning `partKey`, so downloading a file of a
    /// merged row talks to the server that actually serves it (BL-018).
    HTTP::Header authHeadersFor(const std::string& partKey) const override;
    HTTP::Header authHeadersFor(const std::string& partKey, int child) const override;

    // ---- personal list (the preferred source's) -------------------------------
    bool canList(const media::Item& item) const override;
    void listWatchlist(const std::string& sortField, media::MediaKind kind, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then, media::OnError error) override;
    void getWatchlistState(const media::Item& item, media::Then<bool> then, media::OnError error) override;
    void setWatchlisted(const media::Item& item, bool add, std::function<void()> then, media::OnError error) override;
    void matchInLibrary(const std::string& guid, media::Then<media::Item> then, media::OnError error) override;

    // ---- household restrictions ----------------------------------------------
    /// Installed by the profile layer when a household profile is selected. The
    /// default is an unrestricted adult profile, so nothing is filtered until a
    /// restricted profile exists — this cannot change today's behaviour.
    void setProfilePolicy(cinema::ProfilePolicy p) { policy = std::move(p); }
    const cinema::ProfilePolicy& profilePolicy() const { return policy; }

    // ---- introspection (settings, tests, diagnostics) -------------------------
    size_t sourceCount() const { return children.size(); }
    const std::vector<Source>& sources() const { return sourceList; }
    /// The source index a row belongs to (0 = preferred) and its native id.
    /// Ids are source-keyed; an old index-based id decodes through the frozen
    /// baseline. Returns false when the named source is no longer present and
    /// leaves `child` at the -2 sentinel (it must not be re-pointed).
    bool decodeId(const std::string& id, int& child, std::string& native) const;
    std::string encodeId(int child, const std::string& native) const;
    /// What the last load of this combined-grid window got from its sources:
    /// distinct-source asked/answered counts and the names that failed. Empty
    /// for a window that has not loaded yet. Used for the on-screen notice (SRC-04).
    GridReport gridReport(const std::string& sectionId, const media::GridQuery& q, size_t size) const;
    /// Active sources that actually carry a library of `kind` ("movie"/"show"),
    /// in preference order, as (stable id, display label). The filter picker
    /// must not offer a source that has no such library: choosing it would be a
    /// saved scope that can only error. Empty until listSections() has run.
    std::vector<std::pair<std::string, std::string>> sourcesWithKind(const std::string& kind) const;
    /// Whether `id`'s own catalog has resolved on this backend instance (a
    /// section list or a recorded catalog failure). False right after a live
    /// Sources rebuild for that source: its saved scope must be kept while it is
    /// still active, even if another source's catalog already arrived.
    bool catalogResolved(const std::string& id) const;

private:
    struct Child {
        Source src;
        media::SourceBinding bind;
        std::unique_ptr<media::Backend> backend;
    };
    /// One-shot completion counter with a deadline — see aggregate/fanout.hpp.
    using Fanout = aggregate::Fanout;

    media::BackendType primaryType() const;
    media::Backend* childAt(int index) const;
    /// Runs `fn(child)` under that child's binding (its URL/token/user for the
    /// duration of the synchronous entry).
    void withBinding(int index, const std::function<void(media::Backend&)>& fn) const;
    /// Drops the items the active profile may not see; returns how many it hid.
    /// Called on the merged output of every route that can show a title.
    size_t applyPolicy(std::vector<media::Item>& items) const;
    /// Wraps a page callback so a route that hands the caller's callback straight
    /// to a child still goes through the policy. Identity when unrestricted, so
    /// the unrestricted path costs nothing.
    media::Then<media::Container<media::Item>> gated(media::Then<media::Container<media::Item>> then) const;
    media::Then<media::Container<media::Hub>> gatedHubs(media::Then<media::Container<media::Hub>> then) const;
    /// Same, for the items inside a list of hubs (Home, Continue Watching).
    size_t applyPolicyToHubs(std::vector<media::Hub>& hubs) const;
    cinema::ProfilePolicy policy;
    /// Absolute image URL for an item coming from `child` (relative paths are
    /// resolved against that child's server, so merged rows keep working art).
    void absolutize(int child, media::Item& item) const;
    void absolutize(int child, media::Hub& hub) const;
    /// Child index owning `id` (falls back to the preferred source).
    int childOf(const std::string& id, std::string& native) const;
    /// Label of a child for the source picker ("Jellyfin · NAS").
    std::string nameOf(int child) const;
    /// Rewrites rows from `child` with the aggregator's id codec and remembers
    /// how to play each of their files (which child, which native item).
    void encodeRows(int child, std::vector<media::Item>& items);
    void encodeHub(int child, media::Hub& hub);
    /// Remembers how to play a merged row's source, and which children carry it.
    void rememberRoute(const std::string& partKey, int child, const std::string& nativeItemId);
    /// The source a part resolves to: the given source when it is a configured
    /// one (the clicked row's source is authoritative; the table is a bounded
    /// cache), otherwise the source that actually serves the path. Never swaps a
    /// file to a different server silently.
    int routedChild(const std::string& partKey, int hint) const;
    void rememberMembers(const std::string& aggId, const std::vector<Route>& members);
    std::vector<Route> membersOf(const std::string& aggId) const;
    /// Keeps a merged row so opening its detail page keeps every source it had.
    void rememberRow(const media::Item& row);
    /// Keeps a combined hub's merged rows, so "see all" shows every source that
    /// fed the row. Its key belongs to no single server ("agg:all:continue", or
    /// the first source's hub path), so asking one server would 404 or answer
    /// with half the row and leave the page waiting.
    void rememberHub(const std::string& key, const std::vector<media::Item>& items);
    /// Serves a window of a remembered combined hub. Returns false when the key
    /// is not a combined hub (a normal, source-owned hub key).
    bool serveMergedHub(const std::string& key, size_t start, size_t size,
        media::Then<media::Container<media::Item>> then) const;

    /// Boundary between the UI thread and the callbacks: `then` always runs on
    /// the UI thread, once, even when the deadline fired first.
    template <typename T>
    struct Job;

    std::vector<Source> sourceList;
    std::vector<std::unique_ptr<Child>> children;
    int deadlineMs = 8000;

    // In-flight requests die with the backend: callbacks check this first.
    std::shared_ptr<std::atomic_bool> alive = std::make_shared<std::atomic_bool>(true);

    // Routes and members: bounded, rebuilt as rows are merged. `mutable` because
    // imageUrl()/downloadUrl() are const but the caches they read are shared.
    // Routes are keyed by (part path, source): two servers may keep the same
    // relative layout, and playback must ask the one the row came from.
    mutable aggregate::RouteTable routes;
    mutable std::map<std::string, std::vector<Route>> members;
    mutable std::map<std::string, media::Item> detailCache;  // agg id -> last merged row
    // Provenance survives the small detail cache: a merged row evicted after
    // 256 other details must still open with its full source list, otherwise a
    // deep-linked detail would hide the selected source. Kept separately and
    // much longer; only the refs (not the row) are retained.
    mutable std::map<std::string, std::vector<media::SourceRef>> provenanceCache;
    mutable std::map<std::string, std::vector<media::Item>> mergedHubs;  // combined hub key -> merged rows
    mutable std::map<int, std::vector<media::Section>> sectionsByChild;  // last listSections(), per child
    // Children whose last catalog (/Views) request failed or timed out. Their
    // libraries are unknown, so a combined grid must name them as not
    // contributing instead of quietly omitting them from the merge.
    mutable std::map<int, std::string> sectionErrors;
    // A combined grid page is built from this growing merge, not re-fetched from
    // the start: page N asks each source only for the rows it has not sent yet.
    // Re-downloading the whole prefix per page is what made the console spin.
    struct GridCache {
        std::vector<std::string> keys;  // native section keys, in task order
        std::vector<size_t> fetched;    // rows already pulled from each source
        std::vector<bool> done;         // that source has no more rows
        std::vector<bool> failed;       // it errored: it contributes no more rows
        std::vector<bool> replied;      // it answered at least one page
        std::vector<int> taskChild;     // source index behind each task slot
        std::vector<long> totals;       // what it reported as its total
        std::vector<std::pair<int, media::Item>> rows;  // sightings, merged on read
    };
    mutable std::map<std::string, GridCache> grids;
    /// Guards the one retry that resolves sections before a combined grid paging.
    mutable bool resolvingSections = false;
    mutable std::pair<int, std::string> lastPlayed{-1, ""};             // source of the last resolved play
    mutable std::mutex cacheMutex;
};

}  // namespace aggregate
