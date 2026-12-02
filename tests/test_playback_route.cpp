/*
    L0 — playback routing when two servers share a relative media path.

    The hardware report is "playback is wrong or refuses after browsing the unified
    library". The route was keyed by the file path alone, so with two authorized
    servers storing the same layout (`/media/Movies/Arrival.mkv` on both — the same
    NAS, a mirrored drive, a re-import) the second registration replaced the
    first: clicking a row could ask the other server for a path it does not serve,
    and the file failed to play.

    These checks pin the properties that make that impossible, without a UI, a
    network or a console:

      * both sources keep their own route for the same path;
      * the clicked row's source wins, even when another source has that path;
      * a path only one source serves still routes without a hint;
      * an ambiguous path never resolves to a different server;
      * re-recording the same (path, source) refreshes it instead of duplicating.

    Build/run:
      g++ -std=gnu++17 -Wall -Iapp/include tests/test_playback_route.cpp -o /tmp/tp && /tmp/tp
*/

#include <cstdio>

#include "api/aggregate/route_table.hpp"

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

int main() {
    const std::string path = "/media/Movies/Arrival.mkv";

    // Two servers, the same relative path: both routes survive.
    RouteTable table;
    table.remember(path, 0, "mv-arrival");
    table.remember(path, 1, "item-77");
    CHECK(table.owners(path) == 2);
    CHECK(table.size() == 1);

    // The clicked row came from source 1: playback must use source 1's item, not
    // the server that happened to be recorded last.
    auto fromClicked = table.find(path, 1);
    CHECK(fromClicked.has_value());
    CHECK(fromClicked->child == 1);
    CHECK(fromClicked->itemId == "item-77");

    auto fromFirst = table.find(path, 0);
    CHECK(fromFirst.has_value());
    CHECK(fromFirst->child == 0);
    CHECK(fromFirst->itemId == "mv-arrival");

    // No hint and two owners: refuse to choose a server for the user.
    CHECK(!table.only(path).has_value());
    CHECK(!table.find(path, -1).has_value());
    // A hint for a source that does not serve this path is not a licence to pick
    // another one either.
    CHECK(!table.find(path, 2).has_value());

    // A path only one source serves routes normally, with or without a hint.
    table.remember("/media/Movies/Heat.mkv", 1, "item-heat");
    auto unique = table.only("/media/Movies/Heat.mkv");
    CHECK(unique.has_value());
    CHECK(unique->child == 1);
    CHECK(unique->itemId == "item-heat");
    CHECK(table.find("/media/Movies/Heat.mkv", 0)->child == 1);

    // Unknown paths and empty keys route nowhere (the caller falls back to the
    // row's own source instead of guessing).
    CHECK(!table.only("/media/Movies/Unknown.mkv").has_value());
    CHECK(table.owners("") == 0);
    CHECK(!table.only("").has_value());

    // Re-recording the same (path, source) refreshes the item id in place: a
    // detail refresh must not turn one source into two.
    table.remember(path, 0, "mv-arrival-2");
    CHECK(table.owners(path) == 2);
    auto refreshed = table.find(path, 0);
    CHECK(refreshed.has_value());
    CHECK(refreshed->itemId == "mv-arrival-2");
    // ... and it must not disturb the other source's route.
    CHECK(table.find(path, 1)->itemId == "item-77");

    // An id with no source (offline cache, saved link) must still go to a server
    // that serves the path: the first owner in preference order, never source 0
    // when source 0 has no such file.
    auto first = table.firstOwner(path);
    CHECK(first.has_value());
    CHECK(first->child == 0);
    CHECK(table.firstOwner("/media/Movies/Heat.mkv")->child == 1);
    CHECK(!table.firstOwner("/media/Movies/Unknown.mkv").has_value());

    // The source hint is authoritative when it names a configured source, even
    // when the table no longer remembers the path (it is a bounded cache and
    // clears itself): a download must not switch to another server.
    RouteTable fresh;
    CHECK(fresh.childFor(path, 1, 2) == 1);
    CHECK(fresh.childFor(path, -1, 2) == 0);
    // An out-of-range hint (a saved id for a source that was removed) must not
    // index past the children: fall back to the preferred source.
    CHECK(fresh.childFor(path, 5, 2) == 0);
    // With routes recorded: the hint wins; with no hint, a unique owner is used.
    CHECK(table.childFor(path, 1, 2) == 1);
    CHECK(table.childFor(path, -1, 2) == 0);
    CHECK(table.childFor("/media/Movies/Heat.mkv", -1, 2) == 1);
    // A hint that names a source the table knows does NOT serve the path (a
    // fallback key taken from another row) resolves to a source that has it.
    CHECK(table.childFor("/media/Movies/Heat.mkv", 0, 2) == 1);
    CHECK(table.childFor(path, 2, 3) == 0);

    // Clearing drops every route (the bounded cache being rebuilt).
    table.clear();
    CHECK(table.size() == 0);
    CHECK(!table.only(path).has_value());

    std::printf("test_playback_route: %d checks passed\n", checks);
    return 0;
}
