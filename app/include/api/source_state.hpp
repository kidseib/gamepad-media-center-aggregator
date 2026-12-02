/*
    PS4flix — one configured source's live state (SRC-01).

    This is the value type the Sources screen renders and the disable guard
    evaluates. It deliberately has no Borealis/HTTP dependency: the guard is a
    pure decision and is tested by the standalone L0 suite.
*/

#pragma once

#include <string>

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
