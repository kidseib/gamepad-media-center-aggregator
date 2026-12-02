/*
    PS4flix — the source-routing half of AggregatedBackend (SRC-01).

    Split out of aggregated_backend.cpp so the real playback and download
    decisions can be exercised by the standalone L0 suite: this file needs no
    provider implementation, AppConfig or Borealis application layer. The
    browsing/fan-out half stays in aggregated_backend.cpp.

    The public behaviour is unchanged: a source-keyed id names its child, the
    RouteTable selects (path, source), and a missing source yields no playback
    URL and no credentials.
*/

#include "api/aggregate/aggregated_backend.hpp"

#include <mutex>
#include <optional>
#include <stdexcept>

#include <borealis/core/logger.hpp>

namespace aggregate {

namespace {
constexpr const char* kSourceOff = kSourceOffMessage;
}

#ifdef AGGREGATE_L0_TEST
AggregatedBackend::AggregatedBackend(std::vector<Source> sources,
    std::vector<std::unique_ptr<media::Backend>> injected, int deadlineMs) : sourceList(std::move(sources)) {
    this->deadlineMs = deadlineMs;
    for (size_t i = 0; i < sourceList.size() && i < injected.size(); ++i) {
        const Source& s = sourceList[i];
        auto child = std::make_unique<Child>();
        child->src = s;
        child->bind.type = s.type;
        child->bind.id = s.id;
        child->bind.name = s.name;
        child->bind.url = s.url;
        child->bind.token = s.token;
        child->bind.userId = s.userId;
        child->bind.addons = s.addons;
        child->backend = std::move(injected[i]);
        children.push_back(std::move(child));
    }
}

AggregatedBackend::~AggregatedBackend() { alive->store(false); }
#endif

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

}  // namespace aggregate
