/*
    PS4flix — live source state (see api/source_status.hpp).
*/

#include "api/source_status.hpp"

#include <algorithm>
#include <cctype>
#include <map>

#include <borealis/core/logger.hpp>
#include <borealis/core/thread.hpp>

#include "api/aggregate/binding.hpp"
#include "api/aggregate/order.hpp"
#include "api/jellyfin/backend.hpp"
#include "api/plex/backend.hpp"
#include "api/stremio/backend.hpp"
#include "utils/config.hpp"

namespace {

std::string typeToken(media::BackendType t) {
    switch (t) {
        case media::BackendType::Jellyfin: return "jellyfin";
        case media::BackendType::Emby: return "emby";
        case media::BackendType::Stremio: return "stremio";
        case media::BackendType::Plex: return "plex";
    }
    return "plex";
}

/// The binding a backend needs for one AppServer, and whether it is complete
/// enough to browse. Mirrors AppConfig's unified-source construction.
bool bindFor(const AppServer& s, media::SourceBinding& b, bool& usable) {
    b.type = AppConfig::backendTypeFromString(s.type);
    b.id = s.id;
    b.name = s.name.empty() ? s.type : s.name;
    b.token = s.access_token;
    b.addons = s.addons;
    usable = true;
    // Mirrors makeUnifiedSource: every browsable row needs a stable source id.
    if (s.id.empty()) {
        usable = false;
        return true;
    }
    if (b.type == media::BackendType::Stremio) {
        // The stable id above is all a Stremio account needs to browse; its
        // catalogs need no server URL, and add-ons may sync after login.
        return true;
    }
    if (s.urls.empty()) {
        usable = false;
        return true;
    }
    b.url = s.urls.front();
    for (const auto& u : AppConfig::instance().getUsers(s.id)) {
        b.userId = u.id;
        if (b.token.empty()) b.token = u.access_token;
        break;
    }
    if (b.token.empty()) usable = false;
    return true;
}

std::shared_ptr<media::Backend> makeBackend(const media::SourceBinding& b) {
    std::shared_ptr<media::Backend> out;
    switch (b.type) {
        case media::BackendType::Jellyfin:
            out = std::make_shared<jellyfin::JellyfinBackend>(media::BackendType::Jellyfin);
            break;
        case media::BackendType::Emby:
            out = std::make_shared<jellyfin::JellyfinBackend>(media::BackendType::Emby);
            break;
        case media::BackendType::Stremio:
            out = std::make_shared<stremio::StremioBackend>();
            break;
        case media::BackendType::Plex:
            out = std::make_shared<plex::PlexBackend>();
            break;
    }
    if (out) out->bindSource(b.token, b.addons);
    return out;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

}  // namespace

std::string SourceStatusBoard::providerLabel(const std::string& type) {
    if (type == "jellyfin") return "JELLYFIN";
    if (type == "emby") return "EMBY";
    if (type == "plex") return "PLEX";
    if (type == "stremio") return "STREMIO";
    return "SOURCE";
}

std::string SourceStatusBoard::plainReason(const std::string& raw) {
    const std::string s = lower(raw);
    if (s.empty()) return "The source did not explain the failure.";
    if (s.find("timeout") != std::string::npos || s.find("timed out") != std::string::npos)
        return "No answer — the server timed out.";
    if (s.find("401") != std::string::npos || s.find("403") != std::string::npos ||
        s.find("unauthor") != std::string::npos || s.find("forbidden") != std::string::npos)
        return "Sign-in was rejected — reconnect this server.";
    if (s.find("404") != std::string::npos) return "The address answered, but not as this server type.";
    if (s.find("refused") != std::string::npos || s.find("unreachable") != std::string::npos ||
        s.find("resolve") != std::string::npos || s.find("no route") != std::string::npos ||
        s.find("connect") != std::string::npos || s.find("network") != std::string::npos)
        return "Server unreachable — check the address and the network.";
    if (s.find("manifest") != std::string::npos || s.find("addon") != std::string::npos ||
        s.find("add-on") != std::string::npos)
        return "An add-on failed to load.";
    // Backend errors are short sentences already; keep them readable and bounded.
    return raw.size() > 140 ? raw.substr(0, 137) + "…" : raw;
}

std::vector<SourceStatus> SourceStatusBoard::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex);
    std::vector<SourceStatus> out;
    out.reserve(entries.size());
    for (const auto& e : entries) out.push_back(e.status);
    return out;
}

void SourceStatusBoard::refreshAll() {
    const auto& servers = AppConfig::instance().getServers();
    const auto disabled = AppConfig::instance().disabledSources();

    // Keep the last answer for a source that is still there: re-probing must not
    // flash every healthy row back to "Not checked".
    std::map<std::string, SourceStatus> previous;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& e : entries) previous[e.status.id] = e.status;
    }

    std::vector<aggregate::SourceChoice> choices;
    std::vector<Entry> next;
    next.reserve(servers.size());
    for (const auto& s : servers) {
        Entry e;
        e.status.id = s.id;
        e.status.name = s.name.empty() ? s.type : s.name;
        e.status.type = s.type;
        auto old = previous.find(s.id);
        if (old != previous.end() && old->second.enabled) {
            // carry the previous state; the probe below refreshes it
            e.status.state = old->second.state;
            e.status.error = old->second.error;
            e.status.libraries = old->second.libraries;
        }
        e.bind = std::make_shared<media::SourceBinding>();
        bool usable = false;
        bindFor(s, *e.bind, usable);
        e.usable = usable;
        e.status.usable = usable;
        e.status.type = typeToken(e.bind->type);
        e.status.enabled = std::find(disabled.begin(), disabled.end(), s.id) == disabled.end();
        if (!e.status.enabled)
            e.status.state = SourceStatus::State::Disabled;
        else if (!usable) {
            e.status.state = SourceStatus::State::Error;
            e.status.error = "Not signed in — reconnect this server.";
        } else if (old == previous.end() || !old->second.enabled) {
            // never probed (or was off): there is no last answer to keep
            e.status.state = SourceStatus::State::Unknown;
        }

        aggregate::SourceChoice c;
        c.id = s.id;
        c.type = e.status.type;
        c.enabled = e.status.enabled;
        c.usable = usable;
        choices.push_back(std::move(c));
        next.push_back(std::move(e));
    }

    // Same comparator as the backend, so the screen's order is the routing order.
    const auto order = aggregate::arrangeSources(choices, AppConfig::instance().sourcePreference(),
        AppConfig::instance().sourceServerOrder());

    std::vector<Entry> sorted;
    sorted.reserve(order.size());
    for (size_t i : order) sorted.push_back(std::move(next[i]));

    uint64_t base = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        entries = std::move(sorted);
        base = ++generation;
        for (size_t i = 0; i < entries.size(); ++i) entries[i].gen = base + i;
        generation = base + entries.size();
    }

    // Probe outside the lock: the callbacks may complete synchronously for a
    // cached backend and re-enter finish().
    std::vector<std::pair<std::string, uint64_t>> todo;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& e : entries)
            if (e.status.enabled && e.usable) todo.emplace_back(e.status.id, e.gen);
    }
    for (const auto& [id, gen] : todo) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (auto& e : entries)
                if (e.status.id == id && e.gen == gen &&
                    e.status.state == SourceStatus::State::Unknown)
                    e.status.state = SourceStatus::State::Probing;
        }
        probe(id, gen);
    }
    publish();
}

void SourceStatusBoard::refresh(const std::string& id) {
    uint64_t gen = 0;
    bool go = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& e : entries) {
            if (e.status.id != id) continue;
            if (!e.status.enabled || !e.usable) return;
            e.status.state = SourceStatus::State::Probing;
            e.status.error.clear();
            gen = e.gen = ++generation;
            go = true;
            break;
        }
    }
    if (go) probe(id, gen);
    publish();
}

void SourceStatusBoard::probe(const std::string& id, uint64_t gen) {
    std::shared_ptr<media::SourceBinding> bind;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& e : entries)
            if (e.status.id == id && e.gen == gen) bind = e.bind;
    }
    if (!bind) return;

    auto backend = makeBackend(*bind);
    if (!backend) {
        finish(id, gen, false, -1, "Unsupported source type.");
        return;
    }

    const int addons = (int)bind->addons.size();
    const bool stremio = bind->type == media::BackendType::Stremio;
    media::ScopedSource scope(bind.get());  // one call reads the binding synchronously
    // Both callbacks own the backend: it stays alive until the source answers,
    // even if the screen re-probes in the meantime, and is released right after.
    backend->listSections(
        [this, id, gen, stremio, addons, backend](media::Container<media::Section> c) {
            finish(id, gen, true, stremio ? addons : (int)c.Items.size(), {});
        },
        [this, id, gen, backend](const std::string& e) { finish(id, gen, false, -1, e); });
}

void SourceStatusBoard::finish(
    const std::string& id, uint64_t gen, bool ok, int libraries, const std::string& error) {
    bool changedNow = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& e : entries) {
            if (e.status.id != id || e.gen != gen) continue;  // a newer probe owns this row
            if (ok) {
                e.status.state = SourceStatus::State::Connected;
                e.status.error.clear();
                e.status.libraries = libraries;
            } else {
                e.status.state = SourceStatus::State::Error;
                e.status.error = plainReason(error);
                e.status.libraries = -1;
            }
            changedNow = true;
            break;
        }
    }
    if (!changedNow) return;
    brls::Logger::info("sources: '{}' {}", id, ok ? "connected" : "failed");
    publish();
}

void SourceStatusBoard::publish() { brls::sync([this]() { this->changed.fire(); }); }
