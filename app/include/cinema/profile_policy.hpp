/*
    PS4flix — the one place a browsing decision may be refused (PRF-02).

    Every route that can put a title in front of a person — Home rows, Continue
    Watching, a library grid, search, details, playback — has to answer the same
    question: may this profile see this item? Answering it in each route is how
    access control leaks: one forgotten path and a Kids profile plays an 18-rated
    film through a deep link.

    So the decision lives here, as pure logic, and every route calls `admit()`.
    Two properties matter more than convenience:

      * **Fail closed.** A Kids profile denies a title whose rating cannot be
        resolved. "We could not tell" is never "therefore it is fine". Providers
        disagree on rating vocabularies (MPAA, TV, FSK, numeric) and some items
        carry nothing at all; an unknown rating is exactly the case an attacker
        benefits from.
      * **Adult profiles are unrestricted by rating.** A household profile with no
        PIN is not a parental control, so restricting it would only make the
        feature look broken. Source and library allowlists still apply to it if
        they are set, because they are curation, not age gating.

    No borealis, no config singleton, no I/O: this is testable on any host
    (`tests/test_profile_policy.cpp`), and the routes only have to pass what they
    already know — the item's rating string, its source and its library.
*/

#pragma once

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <vector>

namespace cinema {

enum class ProfileKind { Adult, Kids };

/// Why a decision came out the way it did. Carried so the UI can say
/// "blocked: rating unknown" instead of showing an unexplained empty row.
struct Decision {
    bool allowed = true;
    std::string reason;

    static Decision allow() { return {true, {}}; }
    static Decision deny(std::string why) { return {false, std::move(why)}; }
};

/// Normalises a provider rating string: upper case, no surrounding space.
inline std::string normalizeRating(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        if (std::isspace((unsigned char)c)) continue;
        out.push_back((char)std::toupper((unsigned char)c));
    }
    return out;
}

/// Minimum age implied by a rating string, or nullopt when it cannot be resolved.
///
/// Deliberately conservative: only vocabularies we can map with confidence are
/// mapped. Anything else — an empty string, a provider-specific label, a country
/// scheme we do not know — returns nullopt so a Kids profile refuses it.
inline std::optional<int> ageOfRating(const std::string& raw) {
    const std::string r = normalizeRating(raw);
    if (r.empty()) return std::nullopt;

    // MPAA / common film and television certificates
    if (r == "G" || r == "U" || r == "TV-Y" || r == "TV-G" || r == "TV-Y7") return 0;
    if (r == "PG" || r == "TV-PG") return 7;
    if (r == "PG13" || r == "PG-13") return 13;
    if (r == "TV-14") return 14;
    if (r == "R" || r == "TV-MA") return 17;
    if (r == "NC17" || r == "NC-17" || r == "X" || r == "AO") return 18;

    // Numeric age schemes: "12", "16+", "FSK 12", "FSK-16", "DE-12", "FR-16",
    // "UK-15". A known country/board prefix is stripped, then the remainder must
    // be digits with at most a trailing '+'. That keeps "K-12" (a US school grade
    // range, not an age) out, which a bare "find the digits" rule would misread.
    static const char* kAgePrefixes[] = {"FSK", "BBFC", "MPAA", "DE", "FR", "UK", "NL", "SE", "NO", "ES", "IT", "BR",
        "PT", "AT", "CH", "DK", "FI", "PL", "CZ"};
    std::string rest = r;
    for (const char* prefix : kAgePrefixes) {
        const std::string p(prefix);
        if (rest.rfind(p, 0) == 0) {
            rest = rest.substr(p.size());
            break;
        }
    }
    while (!rest.empty() && (rest.front() == '-' || rest.front() == '_')) rest.erase(rest.begin());
    if (rest.empty()) return std::nullopt;

    size_t digits = 0;
    while (digits < rest.size() && std::isdigit((unsigned char)rest[digits])) ++digits;
    if (digits == 0 || digits > 2) return std::nullopt;
    const bool plusOnly = digits + 1 == rest.size() && rest[digits] == '+';
    if (digits != rest.size() && !plusOnly) return std::nullopt;

    const int age = std::stoi(rest.substr(0, digits));
    // A bare number in a rating field is an age in every scheme that uses one;
    // clamp to something sane so "9999" cannot be read as "very old".
    if (age < 0 || age > 21) return std::nullopt;
    return age;
}

/// What a profile is allowed to see.
struct ProfilePolicy {
    ProfileKind kind = ProfileKind::Adult;
    /// Kids profiles refuse a title whose implied age is above this.
    int maxAge = 7;
    /// Approved sources (server ids). Empty means "no source restriction".
    std::vector<std::string> allowedSources;
    /// Approved libraries (section ids). Empty means "no library restriction".
    std::vector<std::string> allowedLibraries;
    /// Optional per-profile PIN, already hashed by the caller. Never a plaintext
    /// field, and never logged: a policy object may end up in a diagnostic dump.
    std::string pinHash;

    static ProfilePolicy adult() { return {}; }

    static ProfilePolicy kids(int maxAge = 7) {
        ProfilePolicy p;
        p.kind = ProfileKind::Kids;
        p.maxAge = maxAge;
        return p;
    }

    bool unrestricted() const {
        return kind == ProfileKind::Adult && allowedSources.empty() && allowedLibraries.empty();
    }

    /// The single decision point. `sourceId` and `libraryId` may be empty when the
    /// caller does not know them (a merged row): an empty value matches an empty
    /// allowlist entry only, so an allowlisted profile never admits an item whose
    /// origin is unknown.
    Decision admit(const std::string& rating, const std::string& sourceId = {},
        const std::string& libraryId = {}) const {
        if (!allowedSources.empty() && !contains(allowedSources, sourceId))
            return Decision::deny("source not approved for this profile");
        if (!allowedLibraries.empty() && !contains(allowedLibraries, libraryId))
            return Decision::deny("library not approved for this profile");

        if (kind == ProfileKind::Adult) return Decision::allow();

        const auto age = ageOfRating(rating);
        if (!age) return Decision::deny("rating unknown - blocked for a kids profile");
        if (*age > maxAge)
            return Decision::deny("rated " + std::to_string(*age) + ", limit " + std::to_string(maxAge));
        return Decision::allow();
    }

    /// Convenience for a list of rows: keeps only what the profile may see.
    /// Returns how many were refused, so a route can say "12 hidden" instead of
    /// silently returning a shorter list.
    template <typename T, typename RatingOf, typename SourceOf>
    size_t filter(std::vector<T>& items, RatingOf ratingOf, SourceOf sourceOf) const {
        if (unrestricted()) return 0;
        size_t hidden = 0;
        items.erase(std::remove_if(items.begin(), items.end(),
                        [&](const T& it) {
                            const bool ok = admit(ratingOf(it), sourceOf(it)).allowed;
                            if (!ok) ++hidden;
                            return !ok;
                        }),
            items.end());
        return hidden;
    }

private:
    static bool contains(const std::vector<std::string>& v, const std::string& key) {
        return std::find(v.begin(), v.end(), key) != v.end();
    }
};

}  // namespace cinema
