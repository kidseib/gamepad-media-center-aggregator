/*
    PS4flix — live state of every configured source (SRC-01).

    The Sources screen must show what is actually true, not a placeholder: a
    source is "connected" because its own API answered `listSections`, and an
    error carries the reason the request failed. The probe is the same verb the
    library uses to discover libraries, so a source that cannot list its
    libraries cannot browse either — the screen and browsing agree.

    A probe builds one temporary backend bound to that source (the same
    `SourceBinding` and `ScopedSource` rules as the unified backend), asks it for
    its sections, and keeps it alive until the callback arrives. Results are
    delivered on the UI thread; `changed` fires once per result so an open
    Sources screen can refresh its rows without polling.

    Deliberately not tied to AggregatedBackend: a household with one server (no
    aggregation) still gets real status, and switching an aggregate source off
    does not remove it from the screen that switches it back on.
*/

#pragma once

#include <borealis/core/event.hpp>
#include <borealis/core/singleton.hpp>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "api/aggregate/binding.hpp"
#include "api/backend.hpp"

struct SourceStatus {
    enum class State {
        Unknown,   ///< not probed yet (screen just opened)
        Probing,   ///< a request is in flight
        Connected, ///< the source answered
        Error,     ///< it answered with an error, or cannot be used at all
        Disabled   ///< switched off by the household: not probed, never browsed
    };

    std::string id;    // AppServer::id
    std::string name;  // display name
    std::string type;  // "jellyfin" | "emby" | "plex" | "stremio"
    bool enabled = true;
    bool usable = true;  // complete enough to browse (url/token/addons present)
    State state = State::Unknown;
    std::string error;   // plain-language reason, empty when connected/disabled
    int libraries = -1;  // sections reported (-1 unknown); Stremio: add-ons loaded
};

class SourceStatusBoard : public brls::Singleton<SourceStatusBoard> {
public:
    /// Every configured source in the household's order (disabled ones included,
    /// so the screen can switch them back on).
    std::vector<SourceStatus> snapshot() const;

    /// Rebuild the list from AppConfig and probe every enabled source.
    void refreshAll();
    /// Probe one source again (its retry affordance), keeping the others' state.
    void refresh(const std::string& id);

    /// Fires on the UI thread whenever one source's state changed.
    brls::Event<> changed;

    static std::string providerLabel(const std::string& type);
    static std::string plainReason(const std::string& raw);

private:
    struct Entry {
        SourceStatus status;
        std::shared_ptr<media::SourceBinding> bind;  // kept alive for the probe lifetime
        bool usable = false;
        uint64_t gen = 0;
    };

    void probe(const std::string& id, uint64_t gen);
    void finish(const std::string& id, uint64_t gen, bool ok, int libraries, const std::string& error);
    void publish();

    mutable std::mutex mutex;
    std::vector<Entry> entries;
    uint64_t generation = 0;
};
