// Tests for api/aggregate/match.hpp: provider ids, title normalization and the
// conservative same-title / same-episode rules. Build:
//   g++ -std=gnu++17 -Iapp/include -Ilibrary/borealis/library/include/borealis/extern
//       tests/test_aggregate_match.cpp -o /tmp/tam && /tmp/tam
#include <cassert>
#include <cstdio>
#include <string>
#include "api/aggregate/match.hpp"

using namespace aggregate;
using media::mediaTypeEpisode;
using media::mediaTypeMovie;
using media::mediaTypeShow;

static int failures = 0;
#define CHECK(x)                                                                       \
    do {                                                                               \
        if (!(x)) {                                                                    \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x);                    \
            ++failures;                                                                \
        }                                                                              \
    } while (0)

static media::Item movie(const std::string& title, int64_t year) {
    media::Item it;
    it.type = mediaTypeMovie;
    it.title = title;
    it.year = year;
    return it;
}

static media::Item episode(int64_t season, int64_t ep) {
    media::Item it;
    it.type = mediaTypeEpisode;
    it.parentIndex = season;
    it.index = ep;
    return it;
}

int main() {
    // ---- normalizeTitle ------------------------------------------------------
    CHECK(normalizeTitle("The Matrix (1999)") == "matrix");
    CHECK(normalizeTitle("Amélie") == "amelie");
    CHECK(normalizeTitle("Fast & Furious") == "fast and furious");
    CHECK(normalizeTitle("  Le   Fabuleux Destin d'Amélie Poulain ") == "fabuleux destin d amelie poulain");
    CHECK(normalizeTitle("2012") == "2012");          // a title that IS a year keeps its digits
    CHECK(normalizeTitle("Blade Runner 2049") == "blade runner");
    CHECK(normalizeTitle("A Quiet Place") == "quiet place");
    CHECK(normalizeTitle("") == "");
    // accents from Latin-1 supplement fold to ASCII
    CHECK(normalizeTitle("Léon: The Professional") == "leon the professional");

    // ---- idsOf ---------------------------------------------------------------
    {
        media::Item jf = movie("The Matrix", 1999);
        jf.guid = "imdb://tt0133093";
        jf.providerIds = "imdb:tt0133093|tmdb:603|tvdb:0";
        Ids ids = idsOf(jf);
        CHECK(ids.imdb == "tt0133093");
        CHECK(ids.tmdb == "603");
        CHECK(!idsConflict(ids, ids));
    }
    {
        // Stremio encodes the IMDB id inside the opaque rating key
        media::Item st = movie("The Matrix", 1999);
        st.ratingKey = "movie:tt0133093";
        st.guid = "tt0133093";
        CHECK(idsOf(st).imdb == "tt0133093");
    }
    {
        // Plex: only the opaque plex:// guid, no external ids at all
        media::Item px = movie("The Matrix", 1999);
        px.guid = "plex://movie/5d776b7a8a758b002f49b2b5";
        CHECK(!idsOf(px).any());
    }
    {
        // an episode id "series:tt0903747:1:2" yields the SHOW's imdb id only
        media::Item ep = episode(1, 2);
        ep.ratingKey = "series:tt0903747:1:2";
        ep.guid = "tt0903747:1:2";
        CHECK(idsOf(ep).imdb == "tt0903747");
    }

    // ---- sameTitle -----------------------------------------------------------
    {
        media::Item a = movie("The Matrix", 1999);
        a.providerIds = "imdb:tt0133093";
        media::Item b = movie("Matrix, The", 1999);
        b.providerIds = "imdb:tt0133093";
        CHECK(sameTitle(keyOf(a), keyOf(b)));  // ids agree, title wording may differ
    }
    {
        media::Item a = movie("The Matrix", 1999);
        a.providerIds = "imdb:tt0133093";
        media::Item b = movie("The Matrix", 1999);
        b.providerIds = "imdb:tt9999999";      // different film, same name
        CHECK(!sameTitle(keyOf(a), keyOf(b)));  // hard veto
    }
    {
        CHECK(sameTitle(keyOf(movie("Blade Runner", 1982)), keyOf(movie("blade runner", 1982))));
        CHECK(sameTitle(keyOf(movie("Blade Runner", 1982)), keyOf(movie("Blade Runner", 1983))));
        CHECK(!sameTitle(keyOf(movie("Blade Runner", 1982)), keyOf(movie("Blade Runner", 2049))));  // sequel
        CHECK(!sameTitle(keyOf(movie("Dune", 1984)), keyOf(movie("Dune", 2021))));                 // remake
    }
    {
        // no year on one side and no ids: refuse (conservative)
        CHECK(!sameTitle(keyOf(movie("Heat", 0)), keyOf(movie("Heat", 1995))));
    }
    {
        // a movie never matches a show with the same name
        media::Item sh = movie("Fargo", 1996);
        sh.type = mediaTypeShow;
        CHECK(!sameTitle(keyOf(movie("Fargo", 1996)), keyOf(sh)));
    }
    {
        // '&' vs 'and'
        CHECK(sameTitle(keyOf(movie("Fast & Furious", 2009)), keyOf(movie("Fast and Furious", 2009))));
    }

    // ---- sameEpisodeSlot -----------------------------------------------------
    CHECK(sameEpisodeSlot(episode(1, 1), episode(1, 1)));
    CHECK(!sameEpisodeSlot(episode(1, 1), episode(2, 1)));   // never across seasons
    CHECK(!sameEpisodeSlot(episode(1, 1), episode(1, 2)));
    CHECK(!sameEpisodeSlot(episode(0, 3), episode(1, 3)));   // specials stay separate
    CHECK(!sameEpisodeSlot(episode(1, 0), episode(1, 0)));   // unknown number: no merge
    CHECK(!sameEpisodeSlot(episode(1, 1), movie("Pilot", 2000)));

    if (failures == 0) {
        std::printf("test_aggregate_match: OK\n");
        return 0;
    }
    std::printf("test_aggregate_match: %d failure(s)\n", failures);
    return 1;
}
