// Tests for api/aggregate/merge.hpp and order.hpp: one row per title, sources
// from every provider kept, episodes merged only on an exact slot.
//   g++ -std=gnu++17 -Iapp/include -Ilibrary/borealis/library/include/borealis/extern
//       tests/test_aggregate_merge.cpp -o /tmp/tam2 && /tmp/tam2
#include <cstdio>
#include <string>
#include <vector>
#include "api/aggregate/merge.hpp"
#include "api/aggregate/order.hpp"

using namespace aggregate;
using media::mediaTypeEpisode;
using media::mediaTypeMovie;

static int failures = 0;
#define CHECK(x)                                                                       \
    do {                                                                               \
        if (!(x)) {                                                                    \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x);                    \
            ++failures;                                                                \
        }                                                                              \
    } while (0)

static media::Media source(const std::string& url, const std::string& label) {
    media::Media m;
    m.label = label;
    m.videoResolution = "1080";
    media::Part p;
    p.key = url;
    m.parts.push_back(p);
    return m;
}

static media::Item film(const std::string& title, int64_t year, const std::string& imdb, const std::string& thumb,
    const std::string& url) {
    media::Item it;
    it.type = mediaTypeMovie;
    it.title = title;
    it.year = year;
    it.providerIds = imdb.empty() ? "" : "imdb:" + imdb;
    it.thumb = thumb;
    it.summary = "";
    it.ratingKey = title;
    it.media.push_back(source(url, ""));
    return it;
}

int main() {
    // ---- one row for a title present on Jellyfin and Stremio ----------------
    {
        std::vector<std::pair<int, media::Item>> sightings;
        sightings.emplace_back(0, film("The Matrix", 1999, "tt0133093", "/Items/1/Images/Primary", "/Videos/1/stream"));
        media::Item st = film("The Matrix", 1999, "tt0133093", "https://images.metahub.space/poster.jpg",
            "https://debrid.example/matrix.mkv");
        st.summary = "A hacker learns the truth.";
        sightings.emplace_back(1, st);
        std::vector<std::string> names = {"Jellyfin · NAS", "Stremio"};
        std::vector<media::Item> rows = mergeList(sightings, names);
        CHECK(rows.size() == 1);
        CHECK(rows[0].media.size() == 2);                       // both sources kept
        CHECK(rows[0].thumb == "/Items/1/Images/Primary");      // preferred source keeps its art
        CHECK(rows[0].summary == "A hacker learns the truth.");  // gap filled from the other source
        CHECK(rows[0].media[1].label == "Stremio");
        CHECK(rows[0].media[0].providerLabel == "Jellyfin · NAS");
        CHECK(rows[0].media[1].providerLabel == "Stremio");
    }

    // ---- same name, different film (different imdb) stays separate ----------
    {
        std::vector<std::pair<int, media::Item>> sightings;
        sightings.emplace_back(0, film("The Matrix", 1999, "tt0133093", "", "u1"));
        sightings.emplace_back(1, film("The Matrix", 1999, "tt1111111", "", "u2"));
        CHECK(mergeList(sightings, {"a", "b"}).size() == 2);
    }

    // ---- preferred order decides the primary row ---------------------------
    {
        // Stremio first in the input, Jellyfin second: the caller sorts sources by
        // preference (order.hpp), so the merged row must take Jellyfin's fields.
        std::vector<std::string> types = {"stremio", "jellyfin"};
        std::vector<size_t> order = sourceOrder(types, defaultPreference());
        CHECK(order.size() == 2 && order[0] == 1 && order[1] == 0);  // jellyfin first
        std::vector<std::pair<int, media::Item>> sorted;
        for (size_t i : order) {
            if (i == 0)
                sorted.emplace_back(0, film("Dune", 2021, "tt1160419", "https://stremio/poster.jpg", "s-url"));
            else
                sorted.emplace_back(1, film("Dune", 2021, "tt1160419", "/Items/9/Images/Primary", "j-url"));
        }
        auto rows = mergeList(sorted, {"Stremio", "Jellyfin"});
        CHECK(rows.size() == 1);
        CHECK(rows[0].thumb == "/Items/9/Images/Primary");
        CHECK(rows[0].media.size() == 2);
    }

    // ---- episodes: exact slot only -----------------------------------------
    {
        auto ep = [](int64_t s, int64_t e, const std::string& url) {
            media::Item it;
            it.type = mediaTypeEpisode;
            it.title = "Ep";
            it.parentIndex = s;
            it.index = e;
            it.ratingKey = "s" + std::to_string(s) + "e" + std::to_string(e) + url;
            it.viewOffset = url == "u1" ? 12000 : 30000;
            it.media.push_back(source(url, ""));
            return it;
        };
        std::vector<std::pair<int, media::Item>> sightings;
        sightings.emplace_back(0, ep(1, 1, "u1"));
        sightings.emplace_back(1, ep(1, 1, "u2"));   // same slot: merged
        sightings.emplace_back(0, ep(1, 2, "u3"));   // next episode: its own row
        sightings.emplace_back(1, ep(2, 1, "u4"));   // same number, other season: own row
        sightings.emplace_back(1, ep(0, 1, "u5"));   // special: own row
        auto rows = mergeList(sightings, {"jf", "st"}, /*episodes=*/true);
        CHECK(rows.size() == 4);
        CHECK(rows[0].media.size() == 2);            // S1E1 has both servers' files
        CHECK(rows[0].viewOffset == 30000);          // furthest position wins
        CHECK(rows[1].media.size() == 1);            // S1E2
        CHECK(rows[2].parentIndex == 2);             // S2E1 separate
        CHECK(rows[3].parentIndex == 0);             // special separate
    }

    // ---- a source already present is not appended twice ---------------------
    {
        std::vector<std::pair<int, media::Item>> sightings;
        sightings.emplace_back(0, film("Heat", 1995, "tt0113277", "", "same-url"));
        sightings.emplace_back(1, film("Heat", 1995, "tt0113277", "", "same-url"));
        auto rows = mergeList(sightings, {"a", "b"});
        CHECK(rows.size() == 1 && rows[0].media.size() == 1);
    }

    // ---- non-mergeable rows (collections) are passed through ----------------
    {
        media::Item box;
        box.type = media::mediaTypeCollection;
        box.title = "Marvel";
        std::vector<std::pair<int, media::Item>> sightings;
        sightings.emplace_back(0, box);
        auto rows = mergeList(sightings, {"a"});
        CHECK(rows.size() == 1 && rows[0].title == "Marvel");
    }

    // ---- source ordering ----------------------------------------------------
    {
        auto pref = defaultPreference();
        CHECK(rankOf("jellyfin", pref) == 0);
        CHECK(rankOf("emby", pref) == 1);
        CHECK(rankOf("plex", pref) == 2);
        CHECK(rankOf("stremio", pref) == 3);
        CHECK(rankOf("unknown", pref) == 4);
        std::vector<size_t> o = sourceOrder({"stremio", "plex", "jellyfin"}, pref);
        CHECK((o == std::vector<size_t>{2, 1, 0}));
        // a pinned server id goes first within its own kind
        std::vector<size_t> p = sourceOrder({"jellyfin", "jellyfin"}, pref, {"slow", "fast"}, {"fast"});
        CHECK(p.size() == 2 && p[0] == 1);
        // user setting: Stremio preferred first
        std::vector<size_t> s = sourceOrder({"jellyfin", "stremio"}, {"stremio", "jellyfin"});
        CHECK(s[0] == 1);
    }

    if (failures == 0) {
        std::printf("test_aggregate_merge: OK\n");
        return 0;
    }
    std::printf("test_aggregate_merge: %d failure(s)\n", failures);
    return 1;
}
