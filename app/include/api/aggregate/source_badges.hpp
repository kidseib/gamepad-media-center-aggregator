/*
    PS4flix — display labels for merged-row source provenance (SRC-03).

    Pure: no Borealis, no provider, no network. The poster badge and the detail
    attribution line both need one thing before they can be honest: a source
    label that stays distinguishable when two configured servers share a display
    name. A duplicate is disambiguated by provider type and host; if those also
    match (two accounts on one server), the stable AppServer id is appended.

    Attribution separately distinguishes "the catalog lists this title" from
    "the selected playback route was confirmed". The UI must never turn the
    first into the second.
*/

#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "api/media/types.hpp"

namespace aggregate {

/// Host[:port] of a configured URL, without scheme, credentials or path.
/// Empty for a non-URL / Stremio row.
inline std::string sourceHost(const std::string& url) {
    const auto scheme = url.find("://");
    const size_t start = scheme == std::string::npos ? 0 : scheme + 3;
    const auto slash = url.find('/', start);
    std::string authority = url.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
    const auto at = authority.rfind('@');
    if (at != std::string::npos) authority = authority.substr(at + 1);
    return authority;
}

namespace detail {

inline std::vector<media::SourceRef> uniqueSources(const std::vector<media::SourceRef>& refs) {
    std::vector<media::SourceRef> out;
    for (const auto& ref : refs) {
        // An id is the strongest identity. Rows that predate source ids fall
        // back to the display name + type + host, but never collapse two
        // different configured servers that happen to share a name.
        const bool seen = std::any_of(out.begin(), out.end(), [&ref](const media::SourceRef& have) {
            if (!ref.id.empty() || !have.id.empty()) return !ref.id.empty() && ref.id == have.id;
            return ref.name == have.name && ref.type == have.type && ref.url == have.url;
        });
        if (!seen) out.push_back(ref);
    }
    // The aggregate's provider order is a merge detail, not a user-facing
    // choice: pagination can hand the same two sources over in the opposite
    // order. Sort by the identity the labels use, so a poster and its detail
    // page never disagree ("Mock Jellyfin + Second Server" both times).
    std::stable_sort(out.begin(), out.end(), [](const media::SourceRef& a, const media::SourceRef& b) {
        if (a.name != b.name) return a.name < b.name;
        if (a.type != b.type) return a.type < b.type;
        if (a.url != b.url) return a.url < b.url;
        return a.id < b.id;
    });
    return out;
}

inline std::string join(const std::vector<std::string>& parts, const std::string& separator) {
    std::string out;
    for (const auto& part : parts) {
        if (!out.empty()) out += separator;
        out += part;
    }
    return out;
}

/// Labels for the unique sources, with duplicate display names expanded.
inline std::vector<std::string> labels(const std::vector<media::SourceRef>& unique) {
    std::vector<std::string> base;
    base.reserve(unique.size());
    for (const auto& ref : unique) {
        if (!ref.name.empty())
            base.push_back(ref.name);
        else if (!ref.id.empty())
            base.push_back(ref.id);
        else
            base.push_back("source");
    }

    std::vector<std::string> out = base;
    for (size_t i = 0; i < unique.size(); ++i) {
        const auto duplicate = std::count(base.begin(), base.end(), base[i]);
        if (duplicate < 2) continue;
        std::string extra = unique[i].type.empty() ? "source" : unique[i].type;
        const std::string host = sourceHost(unique[i].url);
        if (!host.empty()) extra += " · " + host;
        out[i] = base[i] + " (" + extra + ")";
    }

    // Same name, type and host (or no host at all) can still collide. The stable
    // source id is the last discriminator; an empty one falls back to position.
    // Count first: appending to one label must not hide the other duplicate.
    std::vector<size_t> labelCounts;
    labelCounts.reserve(out.size());
    for (const auto& label : out) labelCounts.push_back((size_t)std::count(out.begin(), out.end(), label));
    for (size_t i = 0; i < out.size(); ++i) {
        if (labelCounts[i] < 2) continue;
        out[i] += unique[i].id.empty() ? " [source " + std::to_string(i + 1) + "]"
                                       : " [" + unique[i].id + "]";
    }
    return out;
}

}  // namespace detail

/// Poster badge text for a merged row: "Jellyfin · NAS + Plex". Empty for a
/// single-source row (nothing to attribute) or when every ref is the same id.
inline std::string sourceBadgeLabel(const std::vector<media::SourceRef>& refs) {
    const auto unique = detail::uniqueSources(refs);
    if (unique.size() < 2) return {};
    // Duplicate display names need their host/id suffix visible. On a small
    // poster chip a single line would truncate the suffix of every source after
    // the first, so those labels stack; distinct names still read as one line.
    bool duplicateName = false;
    for (size_t i = 0; i < unique.size() && !duplicateName; ++i)
        for (size_t j = i + 1; j < unique.size(); ++j)
            if (!unique[i].name.empty() && unique[i].name == unique[j].name) {
                duplicateName = true;
                break;
            }
    return detail::join(detail::labels(unique), duplicateName ? "\n" : " + ");
}

/// One source's display label, using the same duplicate-name disambiguation as
/// the poster badge. `refs` should list every configured source that could
/// appear in the same UI (active or not), so a duplicate is recognisable even
/// when only one of the two is currently enabled. Empty when `id` is unknown.
inline std::string sourceLabelForId(const std::vector<media::SourceRef>& refs, const std::string& id) {
    if (id.empty()) return {};
    const auto unique = detail::uniqueSources(refs);
    const auto labels = detail::labels(unique);
    for (size_t i = 0; i < unique.size(); ++i)
        if (unique[i].id == id) return labels[i];
    return {};
}

/// How certain the selected playback route is.
enum class PlaybackRouteState {
    CatalogOnly,  // metadata names a source; no resolve has been confirmed
    Confirmed,    // a playback resolve answered for this source
};

/// Detail-page attribution. Empty when there is no choice to explain (fewer than
/// two distinct sources). The catalog-only wording names the selected source
/// without claiming it is confirmed or playable; the confirmed wording is only
/// used after a real playback resolve.
inline std::string sourceAttributionLine(const std::vector<media::SourceRef>& refs,
    const std::string& selectedSourceId, const std::string& selectedSourceName,
    PlaybackRouteState state = PlaybackRouteState::CatalogOnly) {
    const auto unique = detail::uniqueSources(refs);
    if (unique.size() < 2) return {};
    const auto labels = detail::labels(unique);

    std::string text = "Catalog lists " + detail::join(labels, ", ");

    std::string selected;
    if (!selectedSourceId.empty()) {
        for (size_t i = 0; i < unique.size(); ++i)
            if (unique[i].id == selectedSourceId) {
                selected = labels[i];
                break;
            }
    }
    if (selected.empty() && !selectedSourceName.empty()) {
        // Legacy rows have no per-media source id. A unique name is safe; a
        // duplicated one is not, so say it is unattributed rather than guess.
        const auto count = std::count_if(unique.begin(), unique.end(),
            [&selectedSourceName](const media::SourceRef& ref) { return ref.name == selectedSourceName; });
        if (count == 1)
            for (size_t i = 0; i < unique.size(); ++i)
                if (unique[i].name == selectedSourceName) {
                    selected = labels[i];
                    break;
                }
        if (selected.empty()) selected = selectedSourceName + " (unattributed)";
    }

    if (selected.empty()) {
        text += "  ·  No playback source selected";
    } else if (state == PlaybackRouteState::Confirmed) {
        text += "  ·  Playback confirmed from " + selected;
    } else {
        text += "  ·  Selected playback source: " + selected;
    }
    return text;
}

}  // namespace aggregate
