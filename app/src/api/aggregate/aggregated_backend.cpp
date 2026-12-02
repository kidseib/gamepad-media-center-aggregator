/*
    GMCA Cinema — unified library backend (see aggregate/aggregated_backend.hpp).

    Threading: the UI thread calls a verb; every child backend then captures its
    request details synchronously and does its own HTTP on brls::async, calling
    back on the UI thread. This class adds one thing: a per-call deadline. It is
    armed on a short-lived thread; whichever comes first — every child answering
    or the deadline — delivers the results collected so far, exactly once.
    Cancellation is by the backend's own lifetime flag, so a row rebuilt during a
    slow request cannot be filled twice.
*/

#include "api/aggregate/aggregated_backend.hpp"

#include <atomic>

#include "utils/load_status.hpp"
#include "api/aggregate/match.hpp"
#include "api/aggregate/merge.hpp"
#include "api/aggregate/window.hpp"
#include "api/jellyfin/backend.hpp"
#include "api/plex/backend.hpp"
#include "api/stremio/backend.hpp"
#include "utils/config.hpp"
#include <borealis/core/application.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/core/thread.hpp>
#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace aggregate {

namespace {

constexpr size_t kMaxMembers = 1024;  // merged show members remembered
constexpr size_t kMaxDetail = 256;    // last merged rows kept for detail opens
constexpr size_t kMaxHubs = 24;       // combined hubs kept for their "see all" page
constexpr size_t kMaxGridPrefix = 1500;  // rows a combined grid keeps merged in memory

/// Combined-section keys ("agg:all:movie"), distinct from the per-source ones
/// ("agg:<child>:<native section key>").
const char* kAllPrefix = "agg:all:";
const char* kIdPrefix = "agg:";
const char* kSourceOff = kSourceOffMessage;

std::string trimPrefix(const std::string& s) { return s.size() > 1 && s.back() == '/' ? s.substr(0, s.size() - 1) : s; }

/// Every fan-out reports its outcome through this one place, so a load that
/// finished on its own, a source that refused and a deadline that expired all
/// leave the same kind of evidence: a log line plus the on-screen line.
void reportFanout(const std::string& label, const Fanout::Report& r) {
    if (r.timedOut) {
        // On-screen, because a console has no log to read without FTP: name the
        // stage, the providers and how many never answered.
        brls::Logger::warning(
            "aggregate: {} deadline fired; {}/{} source(s) silent ({}); partial results follow", label, r.silent,
            r.total, ui::sourceSummary());
        if (r.silent > 0) {
            std::string text =
                label + ": " + std::to_string(r.silent) + " of " + std::to_string(r.total) + " source(s) did not answer";
            brls::sync([text]() { brls::Application::notify(text); });
            // Sticky on the diagnostics line: the partial result that arrives
            // right after this must not hide why it is partial.
            ui::LoadStatus::instance().warn(label,
                std::to_string(r.silent) + " of " + std::to_string(r.total) + " source(s) silent after " +
                    std::to_string(r.ms) + " ms · " + ui::sourceSummary());
        }
        return;
    }
    // Every source answered before the deadline: the line the capture job quotes
    // to prove a load really finished on its own.
    brls::Logger::info("aggregate: {} all {}/{} source(s) answered in {} ms ({})", label, r.answered, r.total, r.ms,
        ui::sourceSummary());
}

/// A fan-out whose outcome is reported under `label`.
std::shared_ptr<Fanout> makeFanout(const std::string& label, int n, std::function<void()> done) {
    return std::make_shared<Fanout>(n, std::move(done),
        [label](const Fanout::Report& r) { reportFanout(label, r); });
}

/// Results of one fan-out, written from whichever thread answers, read once.
template <typename T>
struct Results {
    std::mutex m;
    std::vector<std::optional<T>> slots;
    explicit Results(size_t n) : slots(n) {}
    void put(size_t i, T v) {
        std::lock_guard<std::mutex> lock(m);
        if (i < slots.size()) slots[i] = std::move(v);
    }
    /// Answers so far, each with the index (child / task) it came from.
    std::vector<std::pair<size_t, T>> entries() {
        std::lock_guard<std::mutex> lock(m);
        std::vector<std::pair<size_t, T>> out;
        for (size_t i = 0; i < slots.size(); ++i)
            if (slots[i]) out.emplace_back(i, std::move(*slots[i]));
        return out;
    }
    std::vector<T> take() {
        std::lock_guard<std::mutex> lock(m);
        std::vector<T> out;
        for (auto& s : slots)
            if (s) out.push_back(std::move(*s));
        return out;
    }
};

}  // namespace

// ---- child + fan-out ---------------------------------------------------------

struct AggregatedBackend::Child {
    Source src;
    media::SourceBinding bind;
    std::unique_ptr<media::Backend> backend;
};

// ---- construction -----------------------------------------------------------

AggregatedBackend::AggregatedBackend(std::vector<Source> sources, int deadlineMs) : sourceList(std::move(sources)) {
    this->deadlineMs = deadlineMs;
    for (const auto& s : sourceList) {
        auto child = std::make_unique<Child>();
        child->src = s;
        child->bind.type = s.type;
        child->bind.id = s.id;
        child->bind.name = s.name;
        child->bind.url = s.url;
        child->bind.token = s.token;
        child->bind.userId = s.userId;
        child->bind.addons = s.addons;
        switch (s.type) {
            case media::BackendType::Jellyfin:
                child->backend.reset(new jellyfin::JellyfinBackend(media::BackendType::Jellyfin));
                break;
            case media::BackendType::Emby:
                child->backend.reset(new jellyfin::JellyfinBackend(media::BackendType::Emby));
                break;
            case media::BackendType::Stremio:
                child->backend.reset(new stremio::StremioBackend());
                break;
            case media::BackendType::Plex:
                child->backend.reset(new plex::PlexBackend());
                break;
        }
        child->backend->bindSource(s.token, s.addons);
        brls::Logger::info("aggregate: source #{} {} ({}), {} addon(s)", children.size(), s.name,
            s.type == media::BackendType::Stremio ? "stremio" : s.type == media::BackendType::Plex ? "plex" : "jellyfin",
            s.addons.size());
        children.push_back(std::move(child));
    }
}

AggregatedBackend::~AggregatedBackend() { alive->store(false); }

// ---- small helpers ----------------------------------------------------------

std::string AggregatedBackend::encodeId(int child, const std::string& native) const {
    // Never emit an index-based id for a live row: that is exactly the form a
    // later reorder would retarget. An unattributable row is encoded against a
    // source that does not exist, so it resolves to the clean unavailable state.
    if (child < 0 || (size_t)child >= children.size()) {
        brls::Logger::warning("aggregate: row '{}' has no source; encoding it as unavailable", native);
        return aggregate::encodeItemId(aggregate::kOrphanSourceId, native);
    }
    const std::string& sourceId = children[child]->src.id;
    if (sourceId.empty()) {
        brls::Logger::warning("aggregate: source #{} has no stable id; row '{}' cannot be routed", child, native);
        return aggregate::encodeItemId(aggregate::kOrphanSourceId, native);
    }
    // Source-keyed: a reorder changes children[] but never this id's meaning.
    return aggregate::encodeItemId(sourceId, native);
}

bool AggregatedBackend::decodeId(const std::string& id, int& child, std::string& native) const {
    aggregate::ParsedItemId parsed;
    if (!aggregate::parseItemId(id, parsed)) return false;
    native = parsed.native;
    std::vector<std::string> ids;
    std::vector<int> legacy;
    ids.reserve(children.size());
    legacy.reserve(children.size());
    for (const auto& c : children) {
        ids.push_back(c->src.id);
        legacy.push_back(c->src.legacyIndex);
    }
    const int resolved = aggregate::resolveSource(parsed, ids, legacy);
    if (resolved < 0) {
        // Ours, but the source it names is gone/off: say so, never re-point it.
        child = kMissingSource;
        return false;
    }
    child = resolved;
    return true;
}

media::BackendType AggregatedBackend::primaryType() const {
    for (const auto& c : children)
        if (c->backend) return c->backend->type();
    return media::BackendType::Plex;
}

media::Backend* AggregatedBackend::childAt(int index) const {
    if (index < 0 || (size_t)index >= children.size()) return nullptr;
    return children[index]->backend.get();
}

void AggregatedBackend::withBinding(int index, const std::function<void(media::Backend&)>& fn) const {
    media::Backend* b = childAt(index);
    if (!b) return;
    media::ScopedSource scope(&children[index]->bind);
    fn(*b);
}

int AggregatedBackend::childOf(const std::string& id, std::string& native) const {
    int child = 0;
    if (decodeId(id, child, native)) return child;
    if (child == kMissingSource) return kMissingSource;  // ours, but that source is gone
    native = id;  // not ours (offline cache, saved link): the preferred source has it
    return 0;
}

std::string AggregatedBackend::nameOf(int child) const {
    if (child < 0 || (size_t)child >= children.size()) return "";
    return children[child]->src.name;
}

void AggregatedBackend::rememberRoute(const std::string& partKey, int child, const std::string& nativeItemId) {
    std::lock_guard<std::mutex> lock(cacheMutex);
    // Keyed by (path, source): two servers can serve the same relative path
    // (the same NAS layout, a mirror), and the second one must not replace the
    // first — that routed playback to a server that does not have the file.
    routes.remember(partKey, child, nativeItemId);
}

void AggregatedBackend::rememberMembers(const std::string& aggId, const std::vector<Route>& memberRoutes) {
    if (aggId.empty() || memberRoutes.size() < 2) return;
    std::lock_guard<std::mutex> lock(cacheMutex);
    if (members.size() > kMaxMembers) members.clear();
    members[aggId] = memberRoutes;
}

std::vector<Route> AggregatedBackend::membersOf(const std::string& aggId) const {
    std::lock_guard<std::mutex> lock(cacheMutex);
    auto it = members.find(aggId);
    if (it != members.end()) return it->second;
    int child = 0;
    std::string native;
    if (decodeId(aggId, child, native)) return {Route{child, native}};
    if (child == kMissingSource) return {Route{kMissingSource, native}};
    return {Route{0, aggId}};
}

void AggregatedBackend::absolutize(int child, media::Item& item) const {
    withBinding(child, [&](media::Backend& b) {
        if (!item.thumb.empty() && item.thumb.rfind("http", 0) != 0) item.thumb = b.imageUrl(item.thumb);
        if (!item.art.empty() && item.art.rfind("http", 0) != 0) item.art = b.imageUrl(item.art);
        if (!item.clearLogo.empty() && item.clearLogo.rfind("http", 0) != 0) item.clearLogo = b.imageUrl(item.clearLogo);
        if (!item.parentThumb.empty() && item.parentThumb.rfind("http", 0) != 0)
            item.parentThumb = b.imageUrl(item.parentThumb);
        if (!item.grandparentThumb.empty() && item.grandparentThumb.rfind("http", 0) != 0)
            item.grandparentThumb = b.imageUrl(item.grandparentThumb);
        if (!item.grandparentArt.empty() && item.grandparentArt.rfind("http", 0) != 0)
            item.grandparentArt = b.imageUrl(item.grandparentArt);
        if (!item.composite.empty() && item.composite.rfind("http", 0) != 0) item.composite = b.imageUrl(item.composite);
    });
}

void AggregatedBackend::absolutize(int child, media::Hub& hub) const {
    for (auto& item : hub.items) absolutize(child, item);
}

namespace {

/// Provider labels, indexed by child, for the merged rows' source text.
std::vector<std::string> namesOf(const std::vector<Source>& srcs) {
    std::vector<std::string> out;
    out.reserve(srcs.size());
    for (const auto& s : srcs) out.push_back(s.name);
    return out;
}

/// Builds a single merged Continue Watching row from whatever sources answered.
media::Container<media::Hub> combineContinueWatching(const std::vector<std::pair<size_t, media::Container<media::Hub>>>& parts,
    const std::vector<std::string>& names, int count) {
    std::vector<std::pair<int, media::Item>> sightings;
    std::string title;
    for (const auto& [idx, container] : parts) {
        for (const auto& hub : container.Items) {
            if (title.empty()) title = hub.title;
            for (const auto& item : hub.items) sightings.emplace_back((int)idx, item);
        }
    }
    auto rows = mergeGroups(sightings, names, /*episodes=*/false);
    std::vector<media::Item> items;
    for (auto& g : rows) items.push_back(std::move(g.item));
    std::stable_sort(items.begin(), items.end(), [](const media::Item& a, const media::Item& b) {
        if (a.lastViewedAt != b.lastViewedAt) return a.lastViewedAt > b.lastViewedAt;
        return a.viewOffset > b.viewOffset;
    });
    media::Hub row;
    // Not a path any server knows: this row is the merge of every source's
    // Continue Watching, so its page comes from the remembered merged hub.
    row.key = "agg:all:continue";
    row.hubIdentifier = "home.continue";
    row.title = title;
    row.type = media::mediaTypeClip;
    for (auto& it : items) {
        if ((int)row.items.size() >= count) break;
        row.items.push_back(std::move(it));
    }
    media::Container<media::Hub> out;
    out.Items.push_back(std::move(row));
    out.TotalRecordCount = 1;
    return out;
}

}  // namespace

// ---- household restrictions --------------------------------------------------

size_t AggregatedBackend::applyPolicy(std::vector<media::Item>& items) const {
    if (policy.unrestricted() || items.empty()) return 0;
    const auto names = namesOf(sourceList);
    size_t hidden = 0;
    items.erase(std::remove_if(items.begin(), items.end(),
                    [&](const media::Item& it) {
                        std::string native;
                        const int child = childOf(it.ratingKey, native);
                        const std::string source =
                            child >= 0 && (size_t)child < names.size() ? names[(size_t)child] : std::string();
                        if (policy.admit(it.contentRating, source).allowed) return false;
                        ++hidden;
                        return true;
                    }),
        items.end());
    return hidden;
}

media::Then<media::Container<media::Item>> AggregatedBackend::gated(
    media::Then<media::Container<media::Item>> then) const {
    if (policy.unrestricted()) return then;
    return [this, then](media::Container<media::Item> c) {
        applyPolicy(c.Items);
        // A total that counts titles the profile cannot see is a lie the UI would
        // page on forever; report what is actually visible.
        if (c.TotalRecordCount > (long)c.Items.size()) c.TotalRecordCount = (long)c.Items.size();
        if (then) then(std::move(c));
    };
}

media::Then<media::Container<media::Hub>> AggregatedBackend::gatedHubs(
    media::Then<media::Container<media::Hub>> then) const {
    if (policy.unrestricted()) return then;
    return [this, then](media::Container<media::Hub> c) {
        applyPolicyToHubs(c.Items);
        if (c.TotalRecordCount > (long)c.Items.size()) c.TotalRecordCount = (long)c.Items.size();
        if (then) then(std::move(c));
    };
}

size_t AggregatedBackend::applyPolicyToHubs(std::vector<media::Hub>& hubs) const {
    if (policy.unrestricted()) return 0;
    size_t hidden = 0;
    for (auto& hub : hubs) hidden += applyPolicy(hub.items);
    // A row emptied by the profile must not stay as a titled but blank carousel.
    hubs.erase(std::remove_if(hubs.begin(), hubs.end(), [](const media::Hub& h) { return h.items.empty(); }),
        hubs.end());
    return hidden;
}


// ---- helpers ----------------------------------------------------------------

void AggregatedBackend::encodeRows(int child, std::vector<media::Item>& items) {
    for (auto& it : items) {
        const std::string native = it.ratingKey.empty() ? it.key : it.ratingKey;
        for (const auto& m : it.media)
            if (!m.parts.empty()) rememberRoute(m.parts.front().key, child, native);
        it.ratingKey = encodeId(child, native);
        it.key = it.ratingKey;
    }
}

void AggregatedBackend::encodeHub(int child, media::Hub& hub) {
    encodeRows(child, hub.items);
    if (!hub.key.empty() && hub.key.rfind(kIdPrefix, 0) != 0) hub.key = encodeId(child, hub.key);
}

void AggregatedBackend::rememberRow(const media::Item& row) {
    if (row.ratingKey.empty()) return;
    std::lock_guard<std::mutex> lock(cacheMutex);
    if (detailCache.size() > kMaxDetail) detailCache.clear();
    detailCache[row.ratingKey] = row;
}

void AggregatedBackend::rememberHub(const std::string& key, const std::vector<media::Item>& items) {
    if (key.empty()) return;
    std::lock_guard<std::mutex> lock(cacheMutex);
    if (mergedHubs.size() >= kMaxHubs) mergedHubs.clear();
    mergedHubs[key] = items;
}

bool AggregatedBackend::serveMergedHub(const std::string& key, size_t start, size_t size,
    media::Then<media::Container<media::Item>> then) const {
    std::vector<media::Item> items;
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = mergedHubs.find(key);
        if (it == mergedHubs.end()) return false;
        items = it->second;
    }
    media::Container<media::Item> out;
    out.StartIndex = (long)start;
    out.TotalRecordCount = (long)items.size();
    for (size_t i = start; i < items.size() && i < start + size; ++i) out.Items.push_back(items[i]);
    if (then) then(std::move(out));
    return true;
}

// ---- capabilities -----------------------------------------------------------

const media::Capabilities& AggregatedBackend::caps() const {
    static const media::Capabilities fallback = [] {
        media::Capabilities c;
        c.listKind = media::ListKind::None;
        return c;
    }();
    if (children.empty() || !children.front()->backend) return fallback;
    return children.front()->backend->caps();
}

// ---- sections ---------------------------------------------------------------

void AggregatedBackend::listSections(media::Then<media::Container<media::Section>> then, media::OnError error) {
    const size_t n = children.size();
    auto res = std::make_shared<Results<media::Container<media::Section>>>(n);
    auto live = alive;
    auto finish = [this, res, then, error, live, n]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, n]() {
            if (!live->load()) return;
            media::Container<media::Section> out;
            bool hasMovies = false, hasShows = false;
            for (const auto& [idx, container] : parts) {
                std::vector<media::Section> own;
                for (auto& sec : container.Items) {
                    if (sec.type == media::mediaTypeMovie) hasMovies = true;
                    if (sec.type == media::mediaTypeShow) hasShows = true;
                    media::Section tagged = sec;
                    tagged.key = encodeId((int)idx, sec.key);
                    own.push_back(tagged);
                }
                {
                    std::lock_guard<std::mutex> lock(cacheMutex);
                    sectionsByChild[(int)idx] = own;
                }
            }
            // Combined rows first: the unified library is the default place to be.
            if (n > 1 && hasMovies) {
                media::Section s;
                s.key = std::string(kAllPrefix) + media::mediaTypeMovie;
                s.type = media::mediaTypeMovie;
                s.title = "All movies";
                out.Items.push_back(s);
            }
            if (n > 1 && hasShows) {
                media::Section s;
                s.key = std::string(kAllPrefix) + media::mediaTypeShow;
                s.type = media::mediaTypeShow;
                s.title = "All shows";
                out.Items.push_back(s);
            }
            for (const auto& [idx, container] : parts) {
                for (auto& sec : container.Items) {
                    media::Section tagged = sec;
                    tagged.key = encodeId((int)idx, sec.key);
                    // name the source so two "Movies" libraries stay distinguishable
                    tagged.title = sec.title + " · " + nameOf((int)idx);
                    out.Items.push_back(tagged);
                }
            }
            if (out.Items.empty() && error) {
                error("no source answered");
                return;
            }
            out.TotalRecordCount = (long)out.Items.size();
            if (then) then(std::move(out));
        });
    };
    auto fan = makeFanout("Library", (int)n, finish);
    fan->arm(deadlineMs);
    for (size_t i = 0; i < n; ++i) {
        auto slot = fan->slot();
        auto bad = [slot](const std::string&) { slot(); };
        withBinding((int)i, [&](media::Backend& b) {
            b.listSections([res, i, slot](media::Container<media::Section> c) {
                res->put(i, std::move(c));
                slot();
            }, bad);
        });
    }
}

std::vector<std::pair<std::string, std::string>> AggregatedBackend::sectionTabs(const std::string& sectionId) {
    int child = 0;
    std::string native;
    if (decodeId(sectionId, child, native)) {
        std::vector<std::pair<std::string, std::string>> out;
        std::string prefix = encodeId(child, "");
        prefix.pop_back();  // "agg:<child>"
        withBinding(child, [&](media::Backend& b) {
            for (auto& tab : b.sectionTabs(native)) out.emplace_back(prefix + ":" + tab.first, tab.second);
        });
        return out;
    }
    return {};  // combined section: the UI's own Suggestions/Collections/Genres
}

void AggregatedBackend::getHomeHubs(int count, bool excludeContinueWatching,
    media::Then<media::Container<media::Hub>> then, media::OnError error) {
    getHomeHubsProgressive(count, excludeContinueWatching, {}, std::move(then), std::move(error));
}

void AggregatedBackend::getHomeHubsProgressive(int count, bool excludeContinueWatching,
    media::Then<media::Container<media::Hub>> preview, media::Then<media::Container<media::Hub>> then,
    media::OnError error) {
    const size_t n = children.size();
    auto res = std::make_shared<Results<media::Container<media::Hub>>>(n);
    auto live = alive;
    // Sources that reported an error (dead, refused, timed out): the row still
    // renders from the others, and both the log and the on-screen line say which
    // fraction answered so "partial" is never mistaken for "complete".
    auto failed = std::make_shared<std::atomic<int>>(0);
    auto finish = [this, res, then, error, live, count, failed, n]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, count, failed, n]() {
            if (!live->load()) return;
            media::Container<media::Hub> out;
            std::vector<media::Hub> hubs;
            for (const auto& [idx, container] : parts) {
                for (const auto& hub : container.Items) {
                    auto same = std::find_if(hubs.begin(), hubs.end(), [&hub](const media::Hub& h) {
                        return !h.title.empty() && h.title == hub.title;
                    });
                    if (same == hubs.end()) {
                        hubs.push_back(hub);
                    } else {
                        for (const auto& it : hub.items) same->items.push_back(it);
                    }
                }
            }
            const auto names = namesOf(sourceList);
            for (auto& hub : hubs) {
                if ((int)out.Items.size() >= count) break;
                std::vector<std::pair<int, media::Item>> sightings;
                for (auto& it : hub.items) {
                    int child = 0;
                    std::string native;
                    if (decodeId(it.ratingKey, child, native)) sightings.emplace_back(child, it);
                    else sightings.emplace_back(0, it);
                }
                auto groups = mergeGroups(sightings, names, /*episodes=*/false);
                hub.items.clear();
                for (auto& g : groups) {
                    if ((int)hub.items.size() >= count) break;
                    rememberRow(g.item);
                    hub.items.push_back(std::move(g.item));
                }
                // The row now carries rows of several sources but keeps the key of
                // the first one: its "see all" page must come from this merge, not
                // from that server alone.
                rememberHub(hub.key, hub.items);
                out.Items.push_back(std::move(hub));
            }
            out.TotalRecordCount = (long)out.Items.size();
            // "answered" is the number of source parts that actually arrived, which
            // is what the merged rows were built from; failures are counted where
            // they happened, so a refused host is reported, not silently dropped.
            const int bad = failed->load();
            const size_t hidden = applyPolicyToHubs(out.Items);
            brls::Logger::info("aggregate: Home rendered {} hub(s) from {}/{} source(s), {} failed, {} hidden ({})",
                out.Items.size(), parts.size(), n, bad, hidden, ui::sourceSummary());
            if (bad > 0) {
                // Sticky, so the success callback that follows cannot hide it.
                ui::LoadStatus::instance().warn("Home",
                    std::to_string(bad) + " of " + std::to_string(n) + " source(s) failed · " +
                        ui::sourceSummary());
            }
            if (then && (!out.Items.empty() || !error)) then(std::move(out));
            else if (error) error("no source answered");
        });
    };
    auto fan = makeFanout("Home", (int)n, finish);
    fan->arm(deadlineMs);
    // Child browsing callbacks are delivered on the UI thread. Build only one
    // provisional snapshot and leave the terminal merge in its normal order.
    auto makePreview = [this, preview, fan, sent = std::make_shared<bool>(false), count](
                           const media::Container<media::Hub>& source)
                           -> std::optional<media::Container<media::Hub>> {
        if (!preview || *sent || count <= 0 || fan->hasFired() || fan->remainingCount() < 2 || source.Items.empty())
            return std::nullopt;
        auto snapshot = source;
        applyPolicyToHubs(snapshot.Items);
        if (snapshot.Items.empty()) return std::nullopt;
        if (snapshot.Items.size() > static_cast<size_t>(count)) snapshot.Items.resize(count);
        snapshot.TotalRecordCount = static_cast<long>(snapshot.Items.size());
        *sent = true;
        return snapshot;
    };
    for (size_t i = 0; i < n; ++i) {
        auto slot = fan->slot();
        withBinding((int)i, [&](media::Backend& b) {
            b.getHomeHubs(count, excludeContinueWatching,
                [this, res, slot, i, live, preview, makePreview](media::Container<media::Hub> c) {
                    if (!live->load()) {
                        slot();
                        return;
                    }
                    for (auto& hub : c.Items) {
                        encodeHub((int)i, hub);
                        for (auto& it : hub.items) absolutize((int)i, it);
                    }
                    auto snapshot = makePreview(c);
                    res->put(i, std::move(c));
                    if (snapshot) preview(std::move(*snapshot));
                    slot();
                }, [slot, failed](const std::string&) {
                    ++*failed;
                    slot();
                });
        });
    }
}

void AggregatedBackend::getSectionHubs(const std::string& sectionId, int count,
    media::Then<media::Container<media::Hub>> then, media::OnError error) {
    int child = 0;
    std::string native;
    if (!decodeId(sectionId, child, native)) {
        if (error) error(child == kMissingSource ? kSourceOff : "not a source section");
        return;
    }
    const auto gatedThen = gatedHubs(then);
    withBinding(child, [&](media::Backend& b) {
        b.getSectionHubs(native, count, [gatedThen](media::Container<media::Hub> c) {
            if (gatedThen) gatedThen(std::move(c));
        }, error);
    });
}

void AggregatedBackend::getContinueWatching(int count, media::Then<media::Container<media::Hub>> then,
    media::OnError error) {
    const size_t n = children.size();
    auto res = std::make_shared<Results<media::Container<media::Hub>>>(n);
    auto live = alive;
    auto names = namesOf(sourceList);
    // A source that refuses or times out contributes no row. Counting it is what
    // makes "the row is short" distinguishable from "the row is empty", which is
    // the difference between a quiet partial render and a silent data loss.
    auto failed = std::make_shared<std::atomic<int>>(0);
    auto finish = [this, res, then, error, live, count, names, failed, n]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, count, names, failed, n]() {
            if (!live->load()) return;
            auto out = combineContinueWatching(parts, names, count);
            if (!out.Items.empty()) rememberHub(out.Items.front().key, out.Items.front().items);
            const int bad = failed->load();
            applyPolicyToHubs(out.Items);  // a kids profile must not resume an adult title
            brls::Logger::info("aggregate: Continue Watching rendered {} row(s) from {}/{} source(s), {} failed ({})",
                out.Items.size(), parts.size(), n, bad, ui::sourceSummary());
            if (bad > 0)
                ui::LoadStatus::instance().warn("Continue Watching",
                    std::to_string(bad) + " of " + std::to_string(n) + " source(s) failed · " + ui::sourceSummary());
            if (then) then(std::move(out));
        });
    };
    auto fan = makeFanout("Continue Watching", (int)n, finish);
    fan->arm(deadlineMs);
    for (size_t i = 0; i < n; ++i) {
        auto slot = fan->slot();
        withBinding((int)i, [&, res, slot, i](media::Backend& b) {
            b.getContinueWatching(count, [this, res, slot, i, live](media::Container<media::Hub> c) {
                if (!live->load()) {
                    slot();
                    return;
                }
                for (auto& hub : c.Items) {
                    encodeHub((int)i, hub);
                    for (auto& it : hub.items) absolutize((int)i, it);
                }
                res->put(i, std::move(c));
                slot();
            }, [slot, failed](const std::string&) {
                ++*failed;
                slot();
            });
        });
    }
}

void AggregatedBackend::getLibraryGrid(const std::string& sectionId, const media::GridQuery& q, size_t start,
    size_t size, media::Then<media::Container<media::Item>> then, media::OnError error) {
    // a source's own library: straight through
    int child = 0;
    std::string native;
    if (decodeId(sectionId, child, native)) {
        // "Open Mock Jellyfin -> Movies" is the obvious way round a Kids profile if
        // this branch skipped the policy, so it is gated like the merged one.
        withBinding(child, [&](media::Backend& b) { b.getLibraryGrid(native, q, start, size, gated(then), error); });
        return;
    }
    if (child == kMissingSource) {
        // A stale section id of a source that was switched off: say so instead of
        // silently showing every other source's library under the same title.
        if (error) error(kSourceOff);
        return;
    }
    // combined section: every source carrying that kind, merged then paginated
    std::string kind;
    const std::string allPrefix(kAllPrefix);
    if (sectionId.rfind(allPrefix, 0) == 0) kind = sectionId.substr(allPrefix.size());
    std::vector<std::pair<int, std::string>> tasks;  // (child, native section key)
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        for (const auto& [idx, secs] : sectionsByChild)
            for (const auto& sec : secs)
                if (kind.empty() || sec.type == kind) {
                    int c = 0;
                    std::string s;
                    if (decodeId(sec.key, c, s)) tasks.emplace_back(c, s);
                }
    }
    if (tasks.empty()) {
        // The section list has not been fetched on THIS instance yet (the common
        // case: the user opens Movies straight from the sidebar). The old code
        // silently asked source 0 for an empty section key — i.e. for its whole
        // library — on every page, which on a console is an endless spinner.
        // Resolve the catalogs once, then retry; a second empty result is an error.
        bool already = false;
        {
            std::lock_guard<std::mutex> lock(cacheMutex);
            already = resolvingSections;
            resolvingSections = true;
        }
        if (already) {
            if (error) error("no catalog for this section");
            return;
        }
        listSections([this, sectionId, q, start, size, then, error](media::Container<media::Section>) {
            getLibraryGrid(sectionId, q, start, size, then, error);
        }, [this, error](const std::string& e) {
            {
                std::lock_guard<std::mutex> lock(cacheMutex);
                resolvingSections = false;
            }
            if (error) error(e);
        });
        return;
    }
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        resolvingSections = false;
    }
    // Incremental paging: the merged prefix is cached per (section, query, page
    // size) and each page fetches only the rows no source has sent yet. Cost is
    // linear in the rows scrolled instead of quadratic in the page number.
    const std::string gridKey = sectionId + "|" + q.sortField + (q.descending ? "|desc" : "|asc") +
                                (q.unwatchedOnly ? "|unwatched" : "") + "|" + q.genreId + "|" +
                                std::to_string((int)q.kind) + "|" + std::to_string(size);
    size_t need = start + size;
    if (need > kMaxGridPrefix) need = kMaxGridPrefix;
    std::vector<size_t> planFrom(tasks.size(), 0), planCount(tasks.size(), 0);
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto& cache = grids[gridKey];
        std::vector<std::string> keys;
        for (auto& t : tasks) keys.push_back(t.second);
        if (cache.keys != keys) {  // sources added/removed: the merge is stale
            cache = GridCache();
            cache.keys = keys;
            cache.fetched.assign(tasks.size(), 0);
            cache.done.assign(tasks.size(), false);
            cache.failed.assign(tasks.size(), false);
            cache.totals.assign(tasks.size(), 0);
        }
        for (size_t t = 0; t < tasks.size(); ++t) {
            if (cache.done[t] || cache.fetched[t] >= need) continue;
            planFrom[t] = cache.fetched[t];
            planCount[t] = need - cache.fetched[t];
        }
    }
    const bool nothingToFetch = std::all_of(planCount.begin(), planCount.end(), [](size_t n) { return n == 0; });
    auto live = alive;
    auto finish = [this, gridKey, then, live, start, size]() {
        if (!live->load()) return;
        brls::sync([this, gridKey, then, start, size, live]() {
            if (!live->load()) return;
            GridCache snap;
            {
                std::lock_guard<std::mutex> lock(cacheMutex);
                auto it = grids.find(gridKey);
                if (it != grids.end()) snap = it->second;
            }
            bool allDone = true;
            long total = 0;
            for (size_t t = 0; t < snap.done.size(); ++t) {
                allDone = allDone && snap.done[t];
                total += snap.totals[t];
            }
            auto names = namesOf(sourceList);
            auto groups = mergeGroups(snap.rows, names, /*episodes=*/false);
            media::Container<media::Item> out;
            for (size_t i = start; i < groups.size() && i < start + size; ++i) {
                rememberRow(groups[i].item);
                out.Items.push_back(groups[i].item);
            }
            out.StartIndex = (long)start;
            out.TotalRecordCount = combinedTotal(allDone, total, (long)groups.size());
            applyPolicy(out.Items);
            int bad = 0;
            for (bool f : snap.failed)
                if (f) ++bad;
            // A source that errored is marked done so the page can finish, which
            // used to make a short merged library look complete. Say it out loud.
            brls::Logger::info("aggregate: grid rendered {} row(s) at {}+{} from {}/{} source(s), {} failed ({})",
                out.Items.size(), start, size, (int)snap.done.size() - bad, (int)snap.done.size(), bad,
                ui::sourceSummary());
            if (then) then(std::move(out));
        });
    };
    if (nothingToFetch) {  // everything this window needs is already merged
        finish();
        return;
    }
    auto fan = makeFanout("Movies & TV Shows", (int)tasks.size(), finish);
    fan->arm(deadlineMs);
    for (size_t t = 0; t < tasks.size(); ++t) {
        auto slot = fan->slot();
        const int c = tasks[t].first;
        const std::string key = tasks[t].second;
        const size_t from = planFrom[t], count = planCount[t];
        if (count == 0) {  // this source is already ahead of the window
            slot();
            continue;
        }
        withBinding(c, [&, slot, t, c, key, from, count, gridKey](media::Backend& b) {
            b.getLibraryGrid(key, q, from, count, [this, slot, t, c, from, count, gridKey, live](
                                                    media::Container<media::Item> cont) {
                if (!live->load()) { slot(); return; }
                encodeRows(c, cont.Items);
                for (auto& it : cont.Items) absolutize(c, it);
                {
                    std::lock_guard<std::mutex> lock(cacheMutex);
                    auto& cache = grids[gridKey];
                    for (auto& it : cont.Items) cache.rows.emplace_back(c, std::move(it));
                    cache.fetched[t] = from + count;
                    cache.done[t] = cont.Items.size() < count;
                    cache.totals[t] = cont.TotalRecordCount;
                }
                slot();
            }, [this, slot, gridKey, t, from, live](const std::string& e) {
                if (!live->load()) { slot(); return; }
                {  // a failing source ends its own rows; it must never stall the page
                    std::lock_guard<std::mutex> lock(cacheMutex);
                    auto& cache = grids[gridKey];
                    if (t < cache.done.size()) cache.done[t] = true;
                    if (t < cache.failed.size()) cache.failed[t] = true;
                }
                brls::Logger::warning("aggregate: grid source #{} failed at offset {}: {}", t, from, e);
                slot();
            });
        });
    }
}

void AggregatedBackend::getCollectionChildren(const std::string& collectionId, size_t start, size_t size,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(collectionId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getCollectionChildren(native, start, size, then, error); });
}

void AggregatedBackend::getHubPage(const std::string& hubKey, size_t start, size_t size,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    // A combined Home row ("agg:all:continue", or a hub several sources fed) has
    // no key any single server can page: its rows are already merged here. Asking
    // a server for it either 404s or returns half the row, which is what left the
    // "see all" screen loading forever on the console.
    if (serveMergedHub(hubKey, start, size, then)) return;
    int child = 0;
    std::string native;
    if (!decodeId(hubKey, child, native)) {
        if (child == kMissingSource) {
            if (error) error(kSourceOff);
            return;
        }
        withBinding(0, [&](media::Backend& b) { b.getHubPage(hubKey, start, size, then, error); });
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getHubPage(native, start, size, then, error); });
}

// ---- detail, children, episodes ---------------------------------------------

void AggregatedBackend::getItemDetail(const std::string& id, bool full, media::Then<media::Item> then,
    media::OnError error) {
    std::string native;
    const int child = childOf(id, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    std::optional<media::Item> cached;
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = detailCache.find(id);
        if (it != detailCache.end()) cached = it->second;
    }
    auto live = alive;
    withBinding(child, [&, id, child, native, cached, then, error, live, full](media::Backend& b) {
        b.getItemDetail(native, full, [this, id, child, native, cached, then, error, live](media::Item fresh) {
            if (!live->load()) return;
            for (const auto& m : fresh.media)
                if (!m.parts.empty()) this->rememberRoute(m.parts.front().key, child, native);
            brls::sync([this, id, child, cached, fresh, then, error, live]() {
                if (!live->load()) return;
                media::Item row = cached ? *cached : fresh;
                if (cached) mergeInto(row, fresh, nameOf(child));
                attributeVersions(row, nameOf(child));
                row.ratingKey = id;
                row.key = id;
                rememberRow(row);
                // Details are reachable by deep link, not only from a row the
                // profile already passed, so they are gated on their own.
                const auto verdict = policy.admit(row.contentRating, nameOf(child));
                if (!verdict.allowed) {
                    brls::Logger::warning("aggregate: '{}' refused for this profile: {}", row.title, verdict.reason);
                    if (error) error("blocked by the active profile: " + verdict.reason);
                    return;
                }
                if (then) then(std::move(row));
            });
        }, error);
    });
}

media::Section AggregatedBackend::sectionOfSync(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    media::Section out;
    withBinding(child, [&](media::Backend& b) { out = b.sectionOfSync(native); });
    return out;
}

std::optional<media::Item> AggregatedBackend::getItemDetailSync(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    std::optional<media::Item> out;
    withBinding(child, [&](media::Backend& b) { out = b.getItemDetailSync(native); });
    return out;
}

std::vector<media::Item> AggregatedBackend::getChildrenSync(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    std::vector<media::Item> out;
    withBinding(child, [&](media::Backend& b) { out = b.getChildrenSync(native); });
    return out;
}

void AggregatedBackend::getChildren(
    const std::string& id, media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(id, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getChildren(native, then, error); });
}

void AggregatedBackend::getArtistAlbums(
    const std::string& artistId, media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(artistId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getArtistAlbums(native, then, error); });
}

void AggregatedBackend::getArtistTracks(
    const std::string& artistId, media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(artistId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getArtistTracks(native, then, error); });
}

void AggregatedBackend::getAllEpisodes(const std::string& showId, bool includeStreams,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    const std::vector<Route> routes = membersOf(showId);
    if (routes.size() == 1 && routes.front().child == kMissingSource) {
        if (error) error(kSourceOff);
        return;
    }
    if (routes.size() < 2) {
        const Route r = routes.empty() ? Route{0, showId} : routes.front();
        withBinding(r.child,
            [&](media::Backend& b) { b.getAllEpisodes(r.itemId, includeStreams, gated(then), error); });
        return;
    }
    // The same show on several servers: one row per (season, episode), every
    // server's availability merged onto it.
    auto res = std::make_shared<Results<media::Container<media::Item>>>(routes.size());
    auto live = alive;
    auto names = namesOf(sourceList);
    auto finish = [this, res, then, error, live, routes, names, showId]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, routes, names, showId]() {
            if (!live->load()) return;
            std::vector<std::pair<int, media::Item>> sightings;
            for (const auto& [idx, container] : parts) {
                if (idx >= routes.size()) continue;
                for (const auto& ep : container.Items) sightings.emplace_back(routes[idx].child, ep);
            }
            auto groups = mergeGroups(sightings, names, /*episodes=*/true);
            for (auto& g : groups) {
                std::vector<Route> membersForRow;
                for (size_t k = 0; k < g.providers.size(); ++k)
                    membersForRow.push_back(Route{g.providers[k], k < g.natives.size() ? g.natives[k] : g.item.ratingKey});
                rememberMembers(g.item.ratingKey, membersForRow);
            }
            media::Container<media::Item> out;
            for (auto& g : groups) out.Items.push_back(std::move(g.item));
            out.TotalRecordCount = (long)out.Items.size();
            applyPolicy(out.Items);  // an episode of a blocked show is blocked too
            if (then) then(std::move(out));
            (void)showId;
        });
    };
    auto fan = makeFanout("Episodes", (int)routes.size(), finish);
    fan->arm(deadlineMs);
    for (size_t i = 0; i < routes.size(); ++i) {
        auto slot = fan->slot();
        const Route r = routes[i];
        withBinding(r.child, [&, res, slot, i, r](media::Backend& b) {
            b.getAllEpisodes(r.itemId, includeStreams, [this, res, slot, i, r](media::Container<media::Item> c) {
                encodeRows(r.child, c.Items);
                for (auto& it : c.Items) absolutize(r.child, it);
                res->put(i, std::move(c));
                slot();
            }, [slot](const std::string&) { slot(); });
        });
    }
}

const std::vector<media::Item>* AggregatedBackend::keptEpisodes(const std::string& showId) const {
    int child = 0;
    std::string native;
    childOf(showId, native);
    decodeId(showId, child, native);
    const std::vector<media::Item>* out = nullptr;
    withBinding(child, [&](media::Backend& b) { out = b.keptEpisodes(native); });
    return out;
}

void AggregatedBackend::getNextUp(
    const std::string& showId, std::function<void(media::Item, bool)> then, media::OnError error) {
    std::string native;
    const int child = childOf(showId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getNextUp(native, then, error); });
}

void AggregatedBackend::getExtras(
    const std::string& id, media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(id, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getExtras(native, then, error); });
}

void AggregatedBackend::getRelated(
    const std::string& id, int count, media::Then<media::Container<media::Hub>> then, media::OnError error) {
    std::string native;
    const int child = childOf(id, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getRelated(native, count, then, error); });
}

void AggregatedBackend::getPersonMedia(const std::string& personId, int count,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(personId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getPersonMedia(native, count, then, error); });
}

// ---- search -----------------------------------------------------------------

void AggregatedBackend::search(const std::string& query, media::MediaKind kind, int limit,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    const size_t n = children.size();
    auto res = std::make_shared<Results<media::Container<media::Item>>>(n);
    auto live = alive;
    auto names = namesOf(sourceList);
    auto finish = [this, res, then, error, live, limit, names]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, limit, names]() {
            if (!live->load()) return;
            std::vector<std::pair<int, media::Item>> sightings;
            for (const auto& [idx, container] : parts)
                for (const auto& it : container.Items) {
                    int child = 0;
                    std::string native;
                    if (decodeId(it.ratingKey, child, native)) sightings.emplace_back(child, it);
                }
            auto groups = mergeGroups(sightings, names, /*episodes=*/false);
            media::Container<media::Item> out;
            for (auto& g : groups) {
                if ((int)out.Items.size() >= limit) break;
                rememberRow(g.item);
                out.Items.push_back(std::move(g.item));
            }
            out.TotalRecordCount = (long)out.Items.size();
            applyPolicy(out.Items);
            if (then) then(std::move(out));
        });
    };
    auto fan = makeFanout("Search", (int)n, finish);
    fan->arm(deadlineMs);
    for (size_t i = 0; i < n; ++i) {
        auto slot = fan->slot();
        withBinding((int)i, [&, res, slot, i](media::Backend& b) {
            b.search(query, kind, limit, [this, res, slot, i](media::Container<media::Item> c) {
                encodeRows((int)i, c.Items);
                for (auto& it : c.Items) absolutize((int)i, it);
                res->put(i, std::move(c));
                slot();
            }, [slot](const std::string&) { slot(); });
        });
    }
}

// ---- recently added / genres / collections / playlists (preferred source) ----

void AggregatedBackend::getRecentlyAdded(
    size_t start, size_t size, media::Then<media::Container<media::Item>> then, media::OnError error) {
    withBinding(0, [&](media::Backend& b) { b.getRecentlyAdded(start, size, then, error); });
}

void AggregatedBackend::getGenres(const std::string& sectionId, media::MediaKind kind,
    media::Then<media::Container<media::Section>> then, media::OnError error) {
    int child = 0;
    std::string native;
    if (!decodeId(sectionId, child, native)) {
        if (child == kMissingSource) {
            if (error) error(kSourceOff);
            return;
        }
        withBinding(0, [&](media::Backend& b) { b.getGenres("", kind, then, error); });
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getGenres(native, kind, then, error); });
}

void AggregatedBackend::getCollections(const std::string& sectionId, size_t start, size_t size,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    int child = 0;
    std::string native;
    if (!decodeId(sectionId, child, native)) {
        if (child == kMissingSource) {
            if (error) error(kSourceOff);
            return;
        }
        withBinding(0, [&](media::Backend& b) { b.getCollections("", start, size, then, error); });
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getCollections(native, start, size, then, error); });
}

void AggregatedBackend::getPlaylists(
    size_t start, size_t size, media::Then<media::Container<media::Item>> then, media::OnError error) {
    withBinding(0, [&](media::Backend& b) { b.getPlaylists(start, size, then, error); });
}

void AggregatedBackend::getPlaylistItems(const std::string& playlistId, size_t start, size_t size,
    media::Then<media::Container<media::Item>> then, media::OnError error) {
    std::string native;
    const int child = childOf(playlistId, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    withBinding(child, [&](media::Backend& b) { b.getPlaylistItems(native, start, size, then, error); });
}

// ---- item actions -----------------------------------------------------------

void AggregatedBackend::markWatched(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    withBinding(child, [&](media::Backend& b) { b.markWatched(native); });
}

void AggregatedBackend::markUnwatched(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    withBinding(child, [&](media::Backend& b) { b.markUnwatched(native); });
}

void AggregatedBackend::clearProgress(const std::string& id) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    withBinding(child, [&](media::Backend& b) { b.clearProgress(native); });
}

// ---- playback ---------------------------------------------------------------

media::PlaybackSource AggregatedBackend::resolvePlayback(
    const media::Item& item, const media::Media& version, const media::PlaybackOptions& opts) {
    // Which source owns the file being played? The route was recorded while the
    // row was merged; a file we have never seen falls back to the row's source.
    std::string idNative;
    aggregate::ParsedItemId parsed;
    const bool prefixed = aggregate::parseItemId(item.ratingKey, parsed);
    const int idChild = childOf(item.ratingKey, idNative);
    if (idChild == kMissingSource) {
        brls::Logger::warning("aggregate: playback of '{}' refused: its source is switched off", item.title);
        throw std::runtime_error(kSourceOff);
    }
    int child = idChild;
    std::string native = idNative.empty() ? item.ratingKey : idNative;
    const std::string key = version.parts.empty() ? std::string() : version.parts.front().key;
    if (!key.empty()) {
        std::optional<SourceRoute> route;
        int owners = 0;
        {
            std::lock_guard<std::mutex> lock(cacheMutex);
            // Use the same (path, source) selection as downloadUrlFor and
            // authHeadersFor: a row's source is authoritative when it serves the
            // path; a version/path only another configured source serves goes to
            // that source; an ambiguous path falls back to the row's source.
            const int routed = routes.childFor(key, prefixed ? idChild : -1, (int)children.size());
            route = routes.find(key, routed);
            owners = routes.owners(key);
        }
        if (route) {
            child = route->child;
            if (child != idChild) {
                // A merged row's alternate version, or an id with no source at
                // all: that source's registration names the item to play.
                if (!route->itemId.empty()) native = route->itemId;
                if (prefixed)
                    brls::Logger::info("aggregate: '{}' version served by source #{}, row from #{}",
                        item.title, child, idChild);
                else
                    brls::Logger::info(
                        "aggregate: '{}' has no source in its id; using source #{} which serves '{}'",
                        item.title, child, key);
            }
            // Same source: the clicked row's own native id is authoritative.
        } else if (owners > 1) {
            // The same path on several sources and no route for the clicked one:
            // never hand the file to a different server, say so and keep the row's
            // own source (which is what the prefix already told us).
            brls::Logger::warning(
                "aggregate: '{}' path '{}' is on {} source(s); playing from the row's source #{}",
                item.title, key, owners, idChild);
        }
    }
    // Defence in depth: every browsing route already filters, but playback is the
    // one place where a miss is unrecoverable, and it is reachable without them.
    const auto verdict = policy.admit(item.contentRating, nameOf(child));
    if (!verdict.allowed) {
        brls::Logger::warning("aggregate: playback of '{}' refused: {}", item.title, verdict.reason);
        throw std::runtime_error("blocked by the active profile: " + verdict.reason);
    }
    media::Item copy = item;
    copy.ratingKey = native;
    copy.key = native;
    media::PlaybackSource out;
    withBinding(child, [&](media::Backend& b) { out = b.resolvePlayback(copy, version, opts); });
    lastPlayed = {child, native};
    brls::Logger::info("aggregate: playing '{}' from source #{}", copy.title, child);
    return out;
}

std::string AggregatedBackend::subtitleSidecarUrl(const std::string& streamKey) const {
    const int child = lastPlayed.first >= 0 ? lastPlayed.first : 0;
    std::string out;
    withBinding(child, [&](media::Backend& b) { out = b.subtitleSidecarUrl(streamKey); });
    return out;
}

void AggregatedBackend::getSubtitles(
    const media::Item& item, media::Then<std::vector<media::Stream>> then, media::OnError error) {
    std::string native;
    const int child = childOf(item.ratingKey, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    media::Item copy = item;
    copy.ratingKey = native;
    copy.key = native;
    withBinding(child, [&](media::Backend& b) { b.getSubtitles(copy, then, error); });
}

std::string AggregatedBackend::subtitleMenuHint() const {
    std::string out;
    withBinding(0, [&](media::Backend& b) { out = b.subtitleMenuHint(); });
    return out;
}

void AggregatedBackend::reportProgress(
    const std::string& id, media::PlayState state, int64_t posMs, int64_t durMs, const std::string& sessionId) {
    int child = 0;
    std::string native;
    childOf(id, native);
    decodeId(id, child, native);
    withBinding(child, [&](media::Backend& b) { b.reportProgress(native, state, posMs, durMs, sessionId); });
    // A merged row played from another source: that source keeps its own progress
    // too, so both servers offer the right resume position next time.
    if (lastPlayed.first >= 0 && lastPlayed.first != child && lastPlayed.second == native) {
        withBinding(lastPlayed.first,
            [&](media::Backend& b) { b.reportProgress(native, state, posMs, durMs, sessionId); });
    }
}

// ---- url helpers ------------------------------------------------------------

std::string AggregatedBackend::imageUrl(const std::string& path, int width, int height) const {
    if (path.rfind("http", 0) == 0) return path;  // already absolute (Stremio, or resolved at merge time)
    std::string out;
    withBinding(0, [&](media::Backend& b) { out = b.imageUrl(path, width, height); });
    return out;
}

std::string AggregatedBackend::imageUrlExternal(const std::string& absoluteUrl, int width, int height) const {
    std::string out;
    withBinding(0, [&](media::Backend& b) { out = b.imageUrlExternal(absoluteUrl, width, height); });
    return out;
}

std::string AggregatedBackend::downloadUrl(const std::string& partKey) const {
    return downloadUrlFor(partKey, -1);
}

int AggregatedBackend::sourceOf(const std::string& itemOrPartKey) const {
    int child = 0;
    std::string native;
    if (!decodeId(itemOrPartKey, child, native)) {
        // A saved id can outlive the source it names (the server was removed or
        // switched off): report that, never an index into today's order.
        return child == kMissingSource ? kMissingSource : -1;
    }
    return (child >= 0 && (size_t)child < children.size()) ? child : kMissingSource;
}

int AggregatedBackend::routedChild(const std::string& partKey, int hint) const {
    // An id that names a source which is gone/switched off resolves to nothing:
    // no URL and no credentials may be produced for it, and it must not borrow
    // whichever source now sits in that position.
    if (hint == kMissingSource) return kMissingSource;
    // A hint that names a configured source is authoritative: it is the source
    // the clicked row came from, and the table is a bounded cache that may have
    // dropped the path (it clears itself when it overflows).
    const int count = (int)children.size();
    const int fallback = (hint >= 0 && hint < count) ? hint : 0;
    int child = fallback;
    int owners = 0;
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        child = routes.childFor(partKey, hint, count);
        owners = routes.owners(partKey);
    }
    if (child != fallback)
        brls::Logger::info(
            "aggregate: '{}' is not served by source #{}; using source #{} which has it", partKey,
            fallback, child);
    else if (owners > 1 && hint < 0)
        brls::Logger::warning(
            "aggregate: '{}' is on {} sources and no source was given; using the preferred source",
            partKey, owners);
    return child;
}

std::string AggregatedBackend::downloadUrlFor(const std::string& partKey, int hint) const {
    const int child = routedChild(partKey, hint);
    if (child < 0) return {};  // switched-off source: no URL
    std::string out;
    withBinding(child, [&](media::Backend& b) { out = b.downloadUrl(partKey); });
    return out;
}

HTTP::Header AggregatedBackend::authHeaders() const {
    HTTP::Header out;
    withBinding(0, [&](media::Backend& b) { out = b.authHeaders(); });
    return out;
}

HTTP::Header AggregatedBackend::authHeadersFor(const std::string& partKey) const {
    return authHeadersFor(partKey, -1);
}

HTTP::Header AggregatedBackend::authHeadersFor(const std::string& partKey, int hint) const {
    const int child = routedChild(partKey, hint);
    if (child < 0) return {};  // switched-off source: no credentials
    HTTP::Header out;
    withBinding(child, [&](media::Backend& b) { out = b.authHeaders(); });
    return out;
}

// ---- personal list: the preferred source's -----------------------------------

bool AggregatedBackend::canList(const media::Item& item) const {
    int child = 0;
    std::string native;
    childOf(item.ratingKey, native);
    decodeId(item.ratingKey, child, native);
    media::Item copy = item;
    copy.ratingKey = native;
    bool out = false;
    withBinding(child, [&](media::Backend& b) { out = b.canList(copy); });
    return out;
}

void AggregatedBackend::listWatchlist(const std::string& sortField, media::MediaKind kind, size_t start,
    size_t size, media::Then<media::Container<media::Item>> then, media::OnError error) {
    const size_t n = children.size();
    if (n <= 1) {
        withBinding(0, [&](media::Backend& b) { b.listWatchlist(sortField, kind, start, size, gated(then), error); });
        return;
    }
    // The household's personal list is the union of every source's own list, not
    // the preferred server's. Before this, the list was identical whatever the
    // active connection was, which read as "the switcher does nothing".
    auto res = std::make_shared<Results<media::Container<media::Item>>>(n);
    auto live = alive;
    auto names = namesOf(sourceList);
    auto finish = [this, res, then, error, live, start, size, names]() {
        if (!live->load()) return;
        auto parts = res->entries();
        brls::sync([this, parts, then, error, live, start, size, names]() {
            if (!live->load()) return;
            std::vector<std::pair<int, media::Item>> sightings;
            long total = 0;
            bool exhausted = false;
            for (const auto& [idx, container] : parts) {
                total += container.TotalRecordCount;
                for (const auto& it : container.Items) {
                    int child = 0;
                    std::string native;
                    if (decodeId(it.ratingKey, child, native)) sightings.emplace_back(child, it);
                }
                if (container.Items.empty() || (long)container.Items.size() < container.TotalRecordCount) exhausted = true;
            }
            auto groups = mergeGroups(sightings, names, /*episodes=*/false);
            media::Container<media::Item> out;
            size_t i = 0;
            for (auto& g : groups) {
                rememberRow(g.item);
                if (i >= start && i < start + size) out.Items.push_back(std::move(g.item));
                ++i;
            }
            out.StartIndex = (long)start;
            out.TotalRecordCount = combinedTotal(exhausted, total, (long)groups.size());
            applyPolicy(out.Items);
            if (then) then(std::move(out));
        });
    };
    auto fan = makeFanout("My List", (int)n, finish);
    fan->arm(deadlineMs);
    for (size_t i = 0; i < n; ++i) {
        auto slot = fan->slot();
        const size_t need = start + size;
        withBinding((int)i, [&, res, slot, i, need, sortField, kind](media::Backend& b) {
            b.listWatchlist(sortField, kind, 0, need,
                [this, res, slot, i](media::Container<media::Item> c) {
                    encodeRows((int)i, c.Items);
                    for (auto& it : c.Items) absolutize((int)i, it);
                    res->put(i, std::move(c));
                    slot();
                },
                [slot](const std::string&) { slot(); });
        });
    }
}

void AggregatedBackend::getWatchlistState(const media::Item& item, media::Then<bool> then, media::OnError error) {
    std::string native;
    const int child = childOf(item.ratingKey, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    media::Item copy = item;
    copy.ratingKey = native;
    withBinding(child, [&](media::Backend& b) { b.getWatchlistState(copy, then, error); });
}

void AggregatedBackend::setWatchlisted(const media::Item& item, bool add, std::function<void()> then,
    media::OnError error) {
    std::string native;
    const int child = childOf(item.ratingKey, native);
    if (child < 0) {
        if (error) error(kSourceOff);
        return;
    }
    media::Item copy = item;
    copy.ratingKey = native;
    withBinding(child, [&](media::Backend& b) { b.setWatchlisted(copy, add, then, error); });
}

void AggregatedBackend::matchInLibrary(const std::string& guid, media::Then<media::Item> then, media::OnError error) {
    withBinding(0, [&](media::Backend& b) { b.matchInLibrary(guid, then, error); });
}

}  // namespace aggregate
