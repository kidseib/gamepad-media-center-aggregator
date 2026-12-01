/*
    GMCA Cinema — one backend instance per configured source.

    Until Alpha 1 the app talked to a single, "active" server: every backend read
    that server's URL/token/user straight from AppConfig. The unified library
    needs several servers alive at once, so a backend can now be *bound* to one
    source for the duration of a call:

        media::SourceBinding src{...};              // the source to use
        auto scope = media::ScopedSource(&src);     // thread-local, RAII
        backend->getHomeHubs(...);                  // reads src's URL/token

    Every backend verb reads its connection details synchronously at entry and
    captures them into its async work, so the scope only has to cover the call
    itself, not the callback. Outside any scope the accessors fall back to the
    active server exactly as before, which keeps single-source installs, the
    connection switcher and the offline catalog behaviour unchanged.

    The thread-local is deliberate: brls::async workers never see a scope, so a
    background worker can only ever fall back to the active source, never pick up
    another source's credentials by accident.
*/

#pragma once

#include <string>
#include <vector>
#include "api/backend.hpp"

namespace media {

/// Everything a backend needs to talk to one configured source.
struct SourceBinding {
    BackendType type = BackendType::Plex;
    std::string id;      // AppServer::id (stable across restarts)
    std::string name;    // display name, used to label merged sources
    std::string url;     // front URL
    std::string token;   // server access token / Stremio account auth key
    std::string userId;  // Jellyfin/Emby user id (empty for Plex/Stremio)
    std::vector<std::string> addons;  // Stremio transport URLs (…/manifest.json)
};

namespace detail {
inline thread_local const SourceBinding* boundSource = nullptr;
}  // namespace detail

/// Installs a binding for the enclosing scope (RAII), restoring the previous one.
class ScopedSource {
public:
    explicit ScopedSource(const SourceBinding* b) : prev(detail::boundSource) { detail::boundSource = b; }
    ~ScopedSource() { detail::boundSource = prev; }
    ScopedSource(const ScopedSource&) = delete;
    ScopedSource& operator=(const ScopedSource&) = delete;

private:
    const SourceBinding* prev;
};

/// The binding in force for `type`, or nullptr when the caller should read the
/// active source from AppConfig. Jellyfin and Emby share one implementation, so
/// either binding serves both.
inline const SourceBinding* boundSourceFor(BackendType type) {
    const SourceBinding* b = detail::boundSource;
    if (!b) return nullptr;
    const bool boundIsJellyfin = b->type == BackendType::Jellyfin || b->type == BackendType::Emby;
    const bool wantJellyfin = type == BackendType::Jellyfin || type == BackendType::Emby;
    return boundIsJellyfin == wantJellyfin ? b : nullptr;
}

}  // namespace media
