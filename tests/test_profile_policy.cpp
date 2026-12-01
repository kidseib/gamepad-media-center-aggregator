/*
    L0 — the profile decision point (`cinema/profile_policy.hpp`).

    Parental control is the one feature where a bug is not a cosmetic defect: a
    Kids profile that plays an 18-rated film, or that silently admits a title with
    no rating, breaks the household promise the whole milestone exists for. These
    checks pin the two properties that make the policy trustworthy:

      * fail closed — an unresolvable rating is refused, never allowed;
      * adult profiles are not age-gated, so the feature does not "break" the
        household profile it is meant to leave alone.

    Build/run:
      g++ -std=gnu++17 -Wall -Iapp/include tests/test_profile_policy.cpp -o /tmp/tp && /tmp/tp
*/

#include <cstdio>
#include <string>
#include <vector>

#include "cinema/profile_policy.hpp"

using namespace cinema;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

/// The vocabularies we claim to understand, and the age each implies.
static int ratingVocabulary() {
    CHECK(ageOfRating("G") == 0);
    CHECK(ageOfRating("TV-Y") == 0);
    CHECK(ageOfRating("TV-G") == 0);
    CHECK(ageOfRating("PG") == 7);
    CHECK(ageOfRating("PG-13") == 13);
    CHECK(ageOfRating("TV-14") == 14);
    CHECK(ageOfRating("R") == 17);
    CHECK(ageOfRating("TV-MA") == 17);
    CHECK(ageOfRating("NC-17") == 18);
    CHECK(ageOfRating("12") == 12);
    CHECK(ageOfRating("FSK 12") == 12);
    CHECK(ageOfRating("DE-16") == 16);
    CHECK(ageOfRating("16+") == 16);
    // case and spacing do not matter
    CHECK(ageOfRating("  pg-13 ") == 13);
    CHECK(ageOfRating("tv-ma") == 17);
    return 0;
}

/// Anything we cannot resolve must be nullopt — the basis of fail-closed.
static int unknownRatings() {
    CHECK(!ageOfRating(""));
    CHECK(!ageOfRating("   "));
    CHECK(!ageOfRating("Not Rated"));
    CHECK(!ageOfRating("NR"));
    CHECK(!ageOfRating("Unrated"));
    CHECK(!ageOfRating("K-12"));   // not a scheme we know
    CHECK(!ageOfRating("9999"));   // absurd number is not "very old"
    CHECK(!ageOfRating("123"));    // three digits: not an age we accept
    return 0;
}

/// A Kids profile refuses what it cannot rate, and everything above its limit.
static int kidsFailClosed() {
    const auto kids = ProfilePolicy::kids(7);

    CHECK(kids.admit("G").allowed);
    CHECK(kids.admit("TV-Y").allowed);
    CHECK(kids.admit("PG").allowed);

    CHECK(!kids.admit("PG-13").allowed);
    CHECK(!kids.admit("R").allowed);
    CHECK(!kids.admit("TV-MA").allowed);

    // the important ones: no rating, an unknown label, a provider-specific string
    CHECK(!kids.admit("").allowed);
    CHECK(!kids.admit("Not Rated").allowed);
    CHECK(!kids.admit("XYZ").allowed);

    // and the reason is carried, so the UI can explain the empty row
    CHECK(kids.admit("").reason.find("unknown") != std::string::npos);
    CHECK(kids.admit("R").reason.find("17") != std::string::npos);
    return 0;
}

/// The limit is inclusive, and moving it moves the boundary.
static int ageBoundary() {
    CHECK(ProfilePolicy::kids(13).admit("PG-13").allowed);
    CHECK(!ProfilePolicy::kids(12).admit("PG-13").allowed);
    CHECK(ProfilePolicy::kids(17).admit("R").allowed);
    CHECK(!ProfilePolicy::kids(16).admit("R").allowed);
    return 0;
}

/// An adult profile is not age-gated: it is the profile the parents use.
static int adultIsNotAgeGated() {
    const auto adult = ProfilePolicy::adult();
    CHECK(adult.admit("R").allowed);
    CHECK(adult.admit("NC-17").allowed);
    CHECK(adult.admit("").allowed);        // unknown rating is fine for an adult
    CHECK(adult.admit("Not Rated").allowed);
    CHECK(adult.unrestricted());
    return 0;
}

/// Approved sources and libraries are curation, and apply to every profile kind.
static int sourceAndLibraryAllowlists() {
    ProfilePolicy adult = ProfilePolicy::adult();
    adult.allowedSources = {"server-kids"};
    CHECK(adult.admit("G", "server-kids").allowed);
    CHECK(!adult.admit("G", "server-adult").allowed);
    // an item whose origin is unknown must not slip through an allowlist
    CHECK(!adult.admit("G", "").allowed);
    CHECK(!adult.unrestricted());

    ProfilePolicy kids = ProfilePolicy::kids(7);
    kids.allowedLibraries = {"lib-kids"};
    CHECK(kids.admit("G", "server", "lib-kids").allowed);
    CHECK(!kids.admit("G", "server", "lib-movies").allowed);
    CHECK(!kids.admit("G", "server", "").allowed);

    // both allowlists are enforced together
    kids.allowedSources = {"server-kids"};
    CHECK(kids.admit("G", "server-kids", "lib-kids").allowed);
    CHECK(!kids.admit("G", "server-adult", "lib-kids").allowed);
    return 0;
}

/// Filtering a row keeps the allowed items and reports what it hid.
static int filterReportsHidden() {
    struct Row {
        std::string id;
        std::string rating;
    };
    std::vector<Row> rows = {{"a", "G"}, {"b", "R"}, {"c", ""}, {"d", "PG"}, {"e", "TV-MA"}};
    const auto kids = ProfilePolicy::kids(7);

    size_t hidden = kids.filter(rows, [](const Row& r) { return r.rating; },
        [](const Row&) { return std::string("server"); });

    // "G" and "PG" survive; "R", the unrated one and "TV-MA" do not
    CHECK(hidden == 3);
    CHECK(rows.size() == 2);
    CHECK(rows[0].id == "a");
    CHECK(rows[1].id == "d");

    // an unrestricted profile does no work at all and hides nothing
    std::vector<Row> untouched = {{"x", "R"}, {"y", ""}};
    CHECK(ProfilePolicy::adult().filter(untouched, [](const Row& r) { return r.rating; },
              [](const Row&) { return std::string(); }) == 0);
    CHECK(untouched.size() == 2);
    return 0;
}

int main() {
    if (ratingVocabulary()) return 1;
    if (unknownRatings()) return 1;
    if (kidsFailClosed()) return 1;
    if (ageBoundary()) return 1;
    if (adultIsNotAgeGated()) return 1;
    if (sourceAndLibraryAllowlists()) return 1;
    if (filterReportsHidden()) return 1;
    std::printf("test_profile_policy: %d checks passed\n", checks);
    return 0;
}
