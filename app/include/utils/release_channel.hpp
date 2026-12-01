#pragma once

#include <cstdio>
#include <string>

/// Cinema's update-channel rules, kept pure so they are testable without Borealis or a
/// network (tests/test_cinema_channel.cpp).
///
/// A Cinema release is published on this fork under a "cinema-vX.Y.Z" tag. GMCA releases —
/// upstream's "vX.Y.Z", and the torrent line's which this branch is based on — carry GMCA's
/// own PS4 title (GMCA00000). Offering one to Cinema would download a package for another
/// application, so every "is this a Cinema release" / "is it newer" decision goes through here.
namespace release_channel {

inline constexpr const char* kTagPrefix = "cinema-v";

/// True for "cinema-v…" tags only. Deliberately strict: a bare "v1.5.0" is GMCA's.
inline bool isCinemaTag(const std::string& tag) {
    const std::string prefix = kTagPrefix;
    return tag.rfind(prefix, 0) == 0 && tag.size() > prefix.size();
}

/// "cinema-v2.0.0-alpha.1" -> "2.0.0-alpha.1"; "v1.5.0" -> "1.5.0"; anything else unchanged.
inline std::string versionOfTag(const std::string& tag) {
    std::string out = tag;
    const std::string prefix = kTagPrefix;
    if (isCinemaTag(out))
        out = out.substr(prefix.size());
    else if (!out.empty() && (out[0] == 'v' || out[0] == 'V'))
        out = out.substr(1);
    return out;
}

inline bool isPrerelease(const std::string& version) { return version.find('-') != std::string::npos; }

/// Is `candidate` a newer version than `current`? Compares X.Y.Z numerically; falls back to a
/// plain string compare when either side is not X.Y.Z. A final release supersedes a prerelease
/// of the same number ("2.0.0" is newer than "2.0.0-alpha.1").
inline bool isNewer(const std::string& candidate, const std::string& current) {
    const std::string latest = versionOfTag(candidate);
    const std::string running = versionOfTag(current);
    auto parse = [](const std::string& s, int out[3]) {
        return std::sscanf(s.c_str(), "%d.%d.%d", &out[0], &out[1], &out[2]) == 3;
    };
    int a[3], b[3];
    if (!parse(latest, a) || !parse(running, b)) return latest.compare(running) > 0;
    for (int i = 0; i < 3; ++i)
        if (a[i] != b[i]) return a[i] > b[i];
    if (latest == running) return false;
    return isPrerelease(running) && !isPrerelease(latest);
}

}  // namespace release_channel
