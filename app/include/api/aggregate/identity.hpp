/*
    PS4flix — aggregated item identity (SRC-01).

    A merged row's id used to be "agg:<child>:<native>", where <child> was the
    source's position in the current aggregate order. Reordering the Sources
    screen therefore changed what an already persisted id meant: an offline
    cache entry, a saved link, a watchlist row or a queued download could open
    the same path on a different server.

    New ids name the source by its stable AppServer id instead:
        agg:s<escaped-source-id>:<native>
    The old numeric form is still understood: its index is resolved against the
    source order frozen in "cinema_source_id_baseline" when this format first
    ran, never against today's order. The helpers are pure so the identity rules
    can be tested without a backend (tests/test_aggregate_identity.cpp).
*/

#pragma once

#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace aggregate {

/// An "agg:" id that names a source which is no longer configured/enabled.
/// Distinct from -1 ("no source given"): it must never fall back to whichever
/// source now occupies the old position.
inline constexpr int kMissingSource = -2;

/// Encoded source name for a row the backend could not attribute to a real
/// source (an invalid child index). It resolves to nothing, so such a row gets
/// the clean "source unavailable" state instead of borrowing another source.
inline constexpr const char* kOrphanSourceId = "\x01orphan";

/// The one plain-language answer for an item whose source was switched off or
/// removed. Shared by routing, detail pages and downloads so they agree.
inline constexpr const char* kSourceOffMessage = "This source is switched off or no longer configured.";

/// Source ids are AppServer ids (Plex client identifiers, Jellyfin server ids,
/// Stremio account ids). They normally contain no colon, but escaping keeps the
/// format unambiguous even when they do.
inline std::string escapeSourceId(const std::string& id) {
    std::string out;
    out.reserve(id.size());
    static const char* hex = "0123456789ABCDEF";
    for (unsigned char c : id) {
        if (c == '%' || c == ':') {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0F]);
        } else if (c < 0x20 || c == 0x7F) {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0F]);
        } else {
            out.push_back((char)c);
        }
    }
    return out;
}

inline bool unescapeSourceId(const std::string& escaped, std::string& out) {
    out.clear();
    for (size_t i = 0; i < escaped.size(); ++i) {
        const char c = escaped[i];
        if (c != '%') {
            out.push_back(c);
            continue;
        }
        if (i + 2 >= escaped.size()) return false;
        auto nibble = [](char h) -> int {
            if (h >= '0' && h <= '9') return h - '0';
            if (h >= 'a' && h <= 'f') return h - 'a' + 10;
            if (h >= 'A' && h <= 'F') return h - 'A' + 10;
            return -1;
        };
        const int hi = nibble(escaped[i + 1]);
        const int lo = nibble(escaped[i + 2]);
        if (hi < 0 || lo < 0) return false;
        out.push_back((char)((hi << 4) | lo));
        i += 2;
    }
    return true;
}

/// What an id says. `item` is false for ids the aggregator did not write (an
/// offline path, a deep link) and for the combined-section keys ("agg:all:…").
struct ParsedItemId {
    bool item = false;
    bool legacy = false;    // "agg:<index>:<native>", written before source ids
    int legacyIndex = -1;
    std::string sourceId;   // stable AppServer id (new form)
    std::string native;     // the item id that source knows
};

inline bool parseItemId(const std::string& id, ParsedItemId& out) {
    out = ParsedItemId();
    const std::string prefix = "agg:";
    if (id.rfind(prefix, 0) != 0) return false;
    if (id.rfind("agg:all:", 0) == 0) return false;  // combined section key
    const size_t colon = id.find(':', prefix.size());
    if (colon == std::string::npos) return false;
    const std::string token = id.substr(prefix.size(), colon - prefix.size());
    if (token.empty()) return false;
    out.native = id.substr(colon + 1);
    if (token[0] == 's') {
        if (!unescapeSourceId(token.substr(1), out.sourceId) || out.sourceId.empty()) return false;
        out.item = true;
        return true;
    }
    for (char c : token)
        if (!std::isdigit((unsigned char)c)) return false;
    out.item = true;
    out.legacy = true;
    out.legacyIndex = std::atoi(token.c_str());
    return true;
}

inline std::string encodeItemId(const std::string& sourceId, const std::string& native) {
    return "agg:s" + escapeSourceId(sourceId) + ":" + native;
}

/// True for a persisted row id the aggregator wrote (new or legacy form). A
/// backend that cannot decode one must treat it as unavailable, never as one of
/// its own native ids.
inline bool isAggregatedItemId(const std::string& id) {
    ParsedItemId parsed;
    return parseItemId(id, parsed);
}

inline std::string encodeLegacyId(int child, const std::string& native) {
    return "agg:" + std::to_string(child) + ":" + native;
}

/// Which configured source a parsed id names, or -1 when it names a source that
/// is no longer configured/enabled. `legacyIndexes[i]` is the frozen old index
/// of sourceIds[i] (-1 for a source added after the format change). Resolution
/// never falls back to the source that now occupies an old index.
inline int resolveSource(const ParsedItemId& parsed, const std::vector<std::string>& sourceIds,
    const std::vector<int>& legacyIndexes) {
    if (!parsed.item) return -1;
    if (parsed.legacy) {
        if (parsed.legacyIndex < 0) return -1;
        for (size_t i = 0; i < legacyIndexes.size() && i < sourceIds.size(); ++i)
            if (legacyIndexes[i] == parsed.legacyIndex) return (int)i;
        return -1;
    }
    for (size_t i = 0; i < sourceIds.size(); ++i)
        if (sourceIds[i] == parsed.sourceId) return (int)i;
    return -1;
}

}  // namespace aggregate
