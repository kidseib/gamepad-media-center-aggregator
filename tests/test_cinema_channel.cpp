// Standalone logic test — Cinema's update channel (app/include/utils/release_channel.hpp).
//
//   c++ -std=gnu++17 -Iapp/include tests/test_cinema_channel.cpp -o /tmp/t && /tmp/t
//
// The rule under test is the one that keeps Cinema from ever being offered a GMCA package:
// only "cinema-v*" tags are Cinema releases, and version comparison ignores the prefix.

#include <cstdio>
#include <string>

#include <utils/release_channel.hpp>

static int failures = 0;
#define CHECK(cond)                                          \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAIL: %s (line %d)\n", #cond, __LINE__); \
            ++failures;                                      \
        }                                                    \
    } while (0)

using namespace release_channel;

int main() {
    // Only Cinema's own tag prefix is a Cinema release.
    CHECK(isCinemaTag("cinema-v2.0.0"));
    CHECK(isCinemaTag("cinema-v2.0.0-alpha.1"));
    CHECK(!isCinemaTag("v1.5.0"));          // upstream GMCA
    CHECK(!isCinemaTag("1.5.0"));
    CHECK(!isCinemaTag("cinema-v"));        // prefix without a version
    CHECK(!isCinemaTag("cinema-2.0.0"));    // wrong prefix shape
    CHECK(!isCinemaTag(""));

    // Tag -> version, for display and comparison.
    CHECK(versionOfTag("cinema-v2.0.0-alpha.1") == "2.0.0-alpha.1");
    CHECK(versionOfTag("cinema-v2.0.0") == "2.0.0");
    CHECK(versionOfTag("v1.5.0") == "1.5.0");
    CHECK(versionOfTag("2.0.0") == "2.0.0");
    CHECK(versionOfTag("") == "");

    // Prerelease detection decides whether a prerelease may be offered.
    CHECK(isPrerelease("2.0.0-alpha.1"));
    CHECK(isPrerelease("2.0.1-beta"));
    CHECK(!isPrerelease("2.0.0"));

    // Numeric comparison, not string comparison.
    CHECK(isNewer("2.0.0", "1.4.10"));
    CHECK(isNewer("2.10.0", "2.9.9"));
    CHECK(!isNewer("1.4.10", "2.0.0"));
    CHECK(!isNewer("2.0.0", "2.0.0"));
    CHECK(isNewer("cinema-v2.1.0", "2.0.0"));
    CHECK(!isNewer("cinema-v2.0.0", "2.0.0"));

    // A final release supersedes a prerelease of the same number, and not the other way round.
    CHECK(isNewer("2.0.0", "2.0.0-alpha.1"));
    CHECK(!isNewer("2.0.0-alpha.2", "2.0.0"));

    // Garbage never crashes and never claims to be newer than something equal.
    CHECK(!isNewer("not-a-version", "not-a-version"));
    CHECK(isNewer("not-a-version-b", "not-a-version-a"));

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("test_cinema_channel: OK\n");
    return 0;
}
