/*
    L0 — SRC-03 source provenance labels.

    Pure rules behind the poster badge and the detail attribution:
      * a merged row with two distinct sources gets a badge; one source does not;
      * duplicate display names stay distinguishable by type/host, then by the
        stable AppServer id;
      * catalog metadata never claims a playback route is confirmed/playable;
      * the selected playback source is always named when one exists.
*/

#include <cstdio>
#include <string>
#include <vector>

#include "api/aggregate/source_badges.hpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        ++checks;                                                       \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                   \
        }                                                               \
    } while (0)

static bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

int main() {
    const media::SourceRef mock{"mock-server", "Mock Jellyfin", "jellyfin", "http://127.0.0.1:8096"};
    const media::SourceRef second{"second-server", "Second Server", "jellyfin", "http://127.0.0.1:8097"};

    // ---- badge: only a real choice is shown --------------------------------
    {
        CHECK(sourceBadgeLabel({}).empty());
        CHECK(sourceBadgeLabel({mock}).empty());
        // The same configured source twice is still one source.
        CHECK(sourceBadgeLabel({mock, mock}).empty());
        const std::string badge = sourceBadgeLabel({mock, second});
        CHECK(badge == "Mock Jellyfin + Second Server");
        // Aggregate provider order must not flip the label between a grid page
        // and Home/detail for the same row.
        CHECK(sourceBadgeLabel({second, mock}) == badge);
    }

    // ---- duplicate display names -------------------------------------------
    {
        const media::SourceRef nas{"nas", "Jellyfin", "jellyfin", "http://192.168.1.10:8096"};
        const media::SourceRef attic{"attic", "Jellyfin", "jellyfin", "http://192.168.1.11:8096"};
        const std::string badge = sourceBadgeLabel({nas, attic});
        CHECK(has(badge, "192.168.1.10:8096"));
        CHECK(has(badge, "192.168.1.11:8096"));
        CHECK(has(badge, "Jellyfin (jellyfin"));
        // One source per line, so a narrow poster chip cannot hide the second
        // host behind an ellipsis.
        CHECK(has(badge, "\n"));
        CHECK(badge.find(" + ") == std::string::npos);

        // Same name, different provider type: the type alone is enough.
        const media::SourceRef emby{"emby", "Living Room", "emby", ""};
        const media::SourceRef plex{"plex", "Living Room", "plex", ""};
        const std::string typed = sourceBadgeLabel({emby, plex});
        CHECK(has(typed, "Living Room (emby)"));
        CHECK(has(typed, "Living Room (plex)"));

        // Same name, type and host (two accounts on one server): stable id is
        // the last discriminator, never an ambiguous duplicate label.
        const media::SourceRef accountA{"acct-a", "Jellyfin", "jellyfin", "http://10.0.0.2:8096"};
        const media::SourceRef accountB{"acct-b", "Jellyfin", "jellyfin", "http://10.0.0.2:8096"};
        const std::string sameHost = sourceBadgeLabel({accountA, accountB});
        CHECK(has(sameHost, "[acct-a]"));
        CHECK(has(sameHost, "[acct-b]"));
        CHECK(sameHost.find("Jellyfin (jellyfin") != std::string::npos);

        // The tab/stage/picker label uses the same disambiguation: a filter on
        // the attic server must read Jellyfin (host), never a bare duplicate.
        CHECK(sourceLabelForId({nas, attic}, "attic") == "Jellyfin (jellyfin · 192.168.1.11:8096)");
        CHECK(sourceLabelForId({nas, attic}, "nas") == "Jellyfin (jellyfin · 192.168.1.10:8096)");
        CHECK(sourceLabelForId({mock, second}, "second-server") == "Second Server");
        CHECK(sourceLabelForId({mock, second}, "missing").empty());
        CHECK(sourceLabelForId({}, "nas").empty());

        // One side has no id: position is the only remaining honest label for
        // it, while the other side keeps its stable id.
        const media::SourceRef nameless{"", "Jellyfin", "jellyfin", ""};
        const media::SourceRef named{"id-b", "Jellyfin", "jellyfin", ""};
        const std::string positional = sourceBadgeLabel({nameless, named});
        CHECK(has(positional, "[source 1]"));
        CHECK(has(positional, "[id-b]"));
        // Two identical id-less refs are one source, not two.
        CHECK(sourceBadgeLabel({nameless, nameless}).empty());
    }

    // ---- host extraction ----------------------------------------------------
    {
        CHECK(sourceHost("http://127.0.0.1:8096") == "127.0.0.1:8096");
        CHECK(sourceHost("https://user:pass@example.test:8920/path") == "example.test:8920");
        CHECK(sourceHost("example.test") == "example.test");
        CHECK(sourceHost("").empty());
    }

    // ---- attribution: catalog is not a confirmation -------------------------
    {
        const std::string line = sourceAttributionLine({second, mock}, "second-server", "Second Server");
        CHECK(has(line, "Catalog lists Mock Jellyfin, Second Server"));
        CHECK(has(line, "Selected playback source: Second Server"));
        CHECK(!has(line, "confirmed"));
        CHECK(!has(line, "playable"));
        CHECK(!has(line, "will play"));

        const std::string confirmed =
            sourceAttributionLine({mock, second}, "second-server", "Second Server", PlaybackRouteState::Confirmed);
        CHECK(has(confirmed, "Playback confirmed from Second Server"));
        CHECK(!has(confirmed, "Selected playback source"));

        const std::string none = sourceAttributionLine({mock, second}, "", "");
        CHECK(has(none, "No playback source selected"));
        CHECK(!has(none, "confirmed"));
    }

    // ---- selected source stays distinguishable ------------------------------
    {
        const media::SourceRef nas{"nas", "Jellyfin", "jellyfin", "http://192.168.1.10:8096"};
        const media::SourceRef attic{"attic", "Jellyfin", "jellyfin", "http://192.168.1.11:8096"};
        const std::string line = sourceAttributionLine({nas, attic}, "attic", "Jellyfin");
        CHECK(has(line, "Selected playback source: Jellyfin (jellyfin"));
        CHECK(has(line, "192.168.1.11:8096"));
        CHECK(!has(line, "192.168.1.10:8096  ·  Selected"));

        // Legacy row: a unique name survives without an id.
        const std::string legacy = sourceAttributionLine({mock, second}, "", "Second Server");
        CHECK(has(legacy, "Selected playback source: Second Server"));
        CHECK(!has(legacy, "unattributed"));

        // A duplicate name with no id must not silently pick one server.
        const std::string ambiguous = sourceAttributionLine({nas, attic}, "", "Jellyfin");
        CHECK(has(ambiguous, "Jellyfin (unattributed)"));
    }

    // ---- one source has nothing to attribute --------------------------------
    {
        CHECK(sourceAttributionLine({}, "", "").empty());
        CHECK(sourceAttributionLine({mock}, "mock-server", "Mock Jellyfin").empty());
        // Same source twice is still one source.
        CHECK(sourceAttributionLine({mock, mock}, "mock-server", "Mock Jellyfin").empty());
    }

    std::printf("test_source_badges: %d checks passed\n", checks);
    return 0;
}
