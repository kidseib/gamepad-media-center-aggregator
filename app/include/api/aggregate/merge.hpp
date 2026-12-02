/*
    GMCA Cinema — merging the same title/episode seen on several sources.

    The aggregator walks its sources in preference order (Jellyfin first by
    default, Stremio last) and hands each item to addTitle()/addEpisode(): the
    first sighting creates the row, later sightings of the SAME identity enrich
    it — filling the fields the first source lacked and appending its playback
    sources. Nothing is overwritten, so the preferred source keeps its artwork
    and wording while the others only add what was missing.

    Episode rows never merge across (season, episode): sameEpisodeSlot() decides,
    and the numbers must be present and positive. A show on two servers therefore
    yields one row per episode, with both servers' sources on it.

    Header-only, no borealis/curl (tests/test_aggregate_merge.cpp).
*/

#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "api/aggregate/match.hpp"
#include "api/media/types.hpp"

namespace aggregate {

/// One merged row: the item the UI shows, plus the source indexes that fed it.
struct Group {
    media::Item item;
    std::vector<int> providers;       // child indexes, in the order they were merged
    std::vector<std::string> natives;  // the native item id each of them contributed
};

namespace detail {

/// Stable identity of one playback source: its playable part URL (or, for a
/// non-playable row, the source id). Used to keep the same file from being
/// appended twice when two sightings of a title carry it.
inline std::string mediaKeyOf(const media::Media& m) {
    if (!m.parts.empty() && !m.parts.front().key.empty()) return "k:" + m.parts.front().key;
    return "s:" + m.sourceId + "|" + m.label;
}

/// Appends `src`'s sources the destination doesn't have yet, tagging each row
/// with the provider it came from (so the picker shows "Jellyfin · 1080p · HEVC"
/// and the user can still choose a specific one). `srcId` is the stable AppServer
/// id, kept on the row so duplicate display names remain distinguishable.
inline void appendSources(media::Item& dst, const media::Item& src, const std::string& srcName,
    const std::string& srcId = {}) {
    std::vector<std::string> have;
    have.reserve(dst.media.size());
    for (const auto& m : dst.media) have.push_back(mediaKeyOf(m));
    for (auto m : src.media) {
        if (!m.playable() && m.kind != media::SourceKind::Debrid && m.kind != media::SourceKind::Direct &&
            m.kind != media::SourceKind::Torrent)
            continue;
        const std::string key = mediaKeyOf(m);
        if (std::find(have.begin(), have.end(), key) != have.end()) continue;
        if (!srcName.empty()) {
            m.providerLabel = srcName;
            m.label = m.label.empty() ? srcName : srcName + " · " + m.label;
        }
        if (!srcId.empty()) m.providerId = srcId;
        have.push_back(key);
        dst.media.push_back(std::move(m));
    }
}

inline bool has(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

inline void addRoles(std::vector<media::Role>& dst, const std::vector<media::Role>& src) {
    std::vector<std::string> names;
    names.reserve(dst.size());
    for (const auto& r : dst) names.push_back(r.tag);
    for (const auto& r : src)
        if (r.tag.empty()) continue;
        else if (!has(names, r.tag)) {
            dst.push_back(r);
            names.push_back(r.tag);
        }
}

}  // namespace detail

inline void attributeVersions(media::Item& item, const std::string& provider, const std::string& providerId = {}) {
    for (auto& m : item.media) {
        if (m.providerLabel.empty()) m.providerLabel = provider;
        if (m.providerId.empty()) m.providerId = providerId;
    }
}

/// Enriches `dst` with everything `src` has and `dst` lacks. `srcName` labels the
/// appended playback sources ("" when they already belong to the row's owner).
inline void mergeInto(media::Item& dst, const media::Item& src, const std::string& srcName,
    const std::string& srcId = {}) {
    if (dst.summary.empty()) dst.summary = src.summary;
    if (dst.thumb.empty()) dst.thumb = src.thumb;
    if (dst.art.empty()) dst.art = src.art;
    if (dst.clearLogo.empty()) dst.clearLogo = src.clearLogo;
    if (dst.guid.empty()) dst.guid = src.guid;
    if (dst.providerIds.empty()) dst.providerIds = src.providerIds;
    if (dst.contentRating.empty()) dst.contentRating = src.contentRating;
    if (dst.originallyAvailableAt.empty()) dst.originallyAvailableAt = src.originallyAvailableAt;
    if (dst.type.empty()) dst.type = src.type;
    if (dst.year <= 0) dst.year = src.year;
    if (dst.duration <= 0) dst.duration = src.duration;
    if (dst.rating <= 0) dst.rating = src.rating;
    if (dst.audienceRating <= 0) dst.audienceRating = src.audienceRating;
    if (dst.addedAt <= 0) dst.addedAt = src.addedAt;
    // the position is the user's, wherever it was saved: keep the furthest one
    if (src.viewOffset > dst.viewOffset) dst.viewOffset = src.viewOffset;
    if (src.viewCount > dst.viewCount) dst.viewCount = src.viewCount;
    if (src.lastViewedAt > dst.lastViewedAt) dst.lastViewedAt = src.lastViewedAt;
    if (src.leafCount > dst.leafCount) dst.leafCount = src.leafCount;
    if (src.viewedLeafCount > dst.viewedLeafCount) dst.viewedLeafCount = src.viewedLeafCount;
    if (src.childCount > dst.childCount) dst.childCount = src.childCount;
    if (dst.librarySectionTitle.empty()) {
        dst.librarySectionID = src.librarySectionID;
        dst.librarySectionTitle = src.librarySectionTitle;
    }
    for (const auto& g : src.genres)
        if (!detail::has(dst.genres, g)) dst.genres.push_back(g);
    detail::addRoles(dst.roles, src.roles);
    detail::addRoles(dst.directors, src.directors);
    if (dst.chapters.empty()) dst.chapters = src.chapters;
    if (dst.markers.empty()) dst.markers = src.markers;
    detail::appendSources(dst, src, srcName, srcId);
}

/// Adds one sighting of a title to `groups`, merging it into the group whose
/// identity matches (sameTitle) or opening a new one. Returns true when merged.
inline bool addTitleGroup(std::vector<Group>& groups, int providerIndex, const media::Item& it,
    const std::string& providerName, const std::string& providerId = {}) {
    if (it.type == media::mediaTypeEpisode || it.type == media::mediaTypeSeason) return false;
    const TitleKey key = keyOf(it);
    if (!key.usable()) return false;  // collection/playlist/photo rows are never merged
    for (auto& g : groups) {
        if (g.item.type != it.type) continue;
        if (!sameTitle(keyOf(g.item), key)) continue;
        mergeInto(g.item, it, providerName, providerId);
        if (std::find(g.providers.begin(), g.providers.end(), providerIndex) == g.providers.end()) {
            g.providers.push_back(providerIndex);
            g.natives.push_back(it.ratingKey);
        }
        return true;
    }
    Group g;
    g.item = it;
    attributeVersions(g.item, providerName, providerId);
    g.providers.push_back(providerIndex);
    g.natives.push_back(it.ratingKey);
    groups.push_back(std::move(g));
    return false;
}

/// Same, for episode rows: the slot must match exactly (sameEpisodeSlot).
inline bool addEpisodeGroup(std::vector<Group>& groups, int providerIndex, const media::Item& it,
    const std::string& providerName, const std::string& providerId = {}) {
    if (it.type != media::mediaTypeEpisode) return false;
    for (auto& g : groups) {
        if (!sameEpisodeSlot(g.item, it)) continue;
        mergeInto(g.item, it, providerName, providerId);
        if (std::find(g.providers.begin(), g.providers.end(), providerIndex) == g.providers.end()) {
            g.providers.push_back(providerIndex);
            g.natives.push_back(it.ratingKey);
        }
        return true;
    }
    Group g;
    g.item = it;
    attributeVersions(g.item, providerName, providerId);
    g.providers.push_back(providerIndex);
    g.natives.push_back(it.ratingKey);
    groups.push_back(std::move(g));
    return false;
}

/// Merges a list of sightings into groups, preserving first-seen order. The
/// aggregator uses this form: it needs each group's per-source native ids to
/// route later calls (episodes, playback) back to the right server.
/// `providerIds` is optional so existing callers/tests keep their behaviour.
inline std::vector<Group> mergeGroups(const std::vector<std::pair<int, media::Item>>& sightings,
    const std::vector<std::string>& providerNames, bool episodes = false,
    const std::vector<std::string>& providerIds = {}) {
    std::vector<Group> groups;
    groups.reserve(sightings.size());
    for (const auto& s : sightings) {
        const std::string name = s.first >= 0 && (size_t)s.first < providerNames.size() ? providerNames[s.first] : "";
        const std::string id = s.first >= 0 && (size_t)s.first < providerIds.size() ? providerIds[s.first] : "";
        const size_t before = groups.size();
        const bool merged = episodes ? addEpisodeGroup(groups, s.first, s.second, name, id)
                                     : addTitleGroup(groups, s.first, s.second, name, id);
        if (!merged && groups.size() == before) {
            Group g;
            g.item = s.second;
            attributeVersions(g.item, name, id);
            g.providers.push_back(s.first);
            g.natives.push_back(s.second.ratingKey);
            groups.push_back(std::move(g));
        }
    }
    return groups;
}

/// Merges a list of sightings into rows, preserving first-seen order.
inline std::vector<media::Item> mergeList(const std::vector<std::pair<int, media::Item>>& sightings,
    const std::vector<std::string>& providerNames, bool episodes = false,
    const std::vector<std::string>& providerIds = {}) {
    std::vector<media::Item> out;
    for (auto& g : mergeGroups(sightings, providerNames, episodes, providerIds)) out.push_back(std::move(g.item));
    return out;
}

}  // namespace aggregate
