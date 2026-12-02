/*
    L0 — SRC-01 source management: which sources are browsed, and in what order.

    The Sources screen lets a household switch a server off and move servers
    around with the controller. Two things must then be true in the library, not
    just on the screen:

      * a disabled (or unusable) source contributes nothing — no merged rows, no
        playback URL, no credentials — even when it is pinned first;
      * the topmost source on the screen is the one routing prefers: merged-row
        owner, automatic picks and download fallback all follow that order.

    These are pure rules (`api/aggregate/order.hpp`), so they are pinned here
    without a UI, a network or a console.

    Build/run:
      g++ -std=gnu++17 -Wall -Iapp/include tests/test_source_arrangement.cpp -o /tmp/ts && /tmp/ts
*/

#include <cstdio>
#include <string>
#include <vector>

#include "api/aggregate/order.hpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static std::vector<std::string> idsOf(const std::vector<SourceChoice>& c, const std::vector<size_t>& idx) {
    std::vector<std::string> out;
    for (size_t i : idx) out.push_back(c[i].id);
    return out;
}

int main() {
    const std::vector<std::string> types = defaultPreference();  // jellyfin, emby, plex, stremio

    // Three servers: Jellyfin (on), Plex (on), Stremio (on). Default order is
    // provider preference.
    std::vector<SourceChoice> c = {
        {"nas-jf", "jellyfin", true, true},
        {"plex", "plex", true, true},
        {"stremio", "stremio", true, true},
    };
    CHECK(idsOf(c, chooseSources(c, types)) == (std::vector<std::string>{"nas-jf", "plex", "stremio"}));
    CHECK(idsOf(c, arrangeSources(c, types)) == (std::vector<std::string>{"nas-jf", "plex", "stremio"}));

    // The user moves Plex to the top: that exact order is the routing order, and
    // the stored ids win over provider preference.
    std::vector<std::string> userOrder = {"plex", "nas-jf", "stremio"};
    CHECK(idsOf(c, chooseSources(c, types, userOrder)) == userOrder);
    CHECK(idsOf(c, arrangeSources(c, types, userOrder)) == userOrder);

    // ... and the same list still shows disabled rows in their place.
    c[1].enabled = false;  // Plex switched off, but still pinned first
    auto display = arrangeSources(c, types, userOrder);
    CHECK(idsOf(c, display) == userOrder);  // disabled keeps its slot on screen
    // Browsing excludes it: no merged row, no URL, no credentials from Plex.
    auto browsed = chooseSources(c, types, userOrder);
    CHECK(idsOf(c, browsed) == (std::vector<std::string>{"nas-jf", "stremio"}));
    CHECK(browsed.size() == 2);

    // A source with no URL/token is unusable whether it is switched on or off:
    // it must never become the preferred source by accident.
    c[1].enabled = true;
    c[1].usable = false;
    CHECK(idsOf(c, chooseSources(c, types, userOrder)) == (std::vector<std::string>{"nas-jf", "stremio"}));

    // The frozen legacy-id baseline is the OLD BROWSABLE order, not the display
    // order: the numeric format indexed chooseSources(), so a disabled source
    // before an enabled one must not take the first slot. Otherwise an old
    // agg:0:<enabled> row would decode to the disabled source and be lost.
    std::vector<SourceChoice> baseline = {
        {"off", "jellyfin", false, true},
        {"on", "jellyfin", true, true},
        {"incomplete", "plex", true, false},
    };
    auto frozen = chooseSources(baseline, types);
    CHECK(idsOf(baseline, frozen) == (std::vector<std::string>{"on"}));
    // The old agg:0 id now decodes to the enabled source, never to the disabled
    // slot it occupied on the Sources screen. A source off at freeze time has no
    // slot: its old ids stay unavailable instead of being guessed onto another.
    CHECK(frozen.size() == 1);
    CHECK(baseline[frozen[0]].id == "on");

    // Everything disabled: buildUnifiedSources contributes nothing. (The app
    // refuses to switch off the last usable source; a hand-edited all-off config
    // must fail closed rather than silently browsing the legacy active source.)
    std::vector<SourceChoice> off = {
        {"a", "jellyfin", false, true},
        {"b", "plex", false, true},
    };
    CHECK(chooseSources(off, types).empty());
    CHECK(chooseSources(off, types).size() == 0);
    // ... while the screen still lists both so they can be switched back on.
    CHECK(arrangeSources(off, types).size() == 2);

    // Two same-provider servers: the user's per-server order decides, not the
    // configured order (the top one is the merged-row owner).
    std::vector<SourceChoice> same = {
        {"slow-jf", "jellyfin", true, true},
        {"fast-jf", "jellyfin", true, true},
        {"plex", "plex", true, true},
    };
    CHECK(idsOf(same, chooseSources(same, types, {"fast-jf", "slow-jf"})) ==
          (std::vector<std::string>{"fast-jf", "slow-jf", "plex"}));
    // Unpinned providers keep their type rank after the pinned ones.
    CHECK(idsOf(same, chooseSources(same, types, {"fast-jf"})) ==
          (std::vector<std::string>{"fast-jf", "slow-jf", "plex"}));

    // A source added after the order was saved (not in the list) goes after the
    // pinned ones but keeps provider preference among unpinned sources.
    std::vector<SourceChoice> added = {
        {"stremio", "stremio", true, true},
        {"nas-jf", "jellyfin", true, true},
    };
    CHECK(idsOf(added, chooseSources(added, types, {"nas-jf"})) == (std::vector<std::string>{"nas-jf", "stremio"}));
    CHECK(idsOf(added, chooseSources(added, types, {})) == (std::vector<std::string>{"nas-jf", "stremio"}));

    std::printf("test_source_arrangement: %d checks passed\n", checks);
    return 0;
}
