/*
    GMCA Cinema — cross-provider title identity and conservative matching.

    Alpha 2 shows ONE row per title even when several sources carry it. Merging
    two different films by accident is worse than showing a duplicate, so the
    rules here are deliberately strict:

      1. A movie never matches a series (kind is part of the key).
      2. A known provider id (IMDB/TMDB/TVDB) that differs on both sides is a
         veto: the two items are not the same title, whatever their names say.
      3. Two equal provider ids match outright (no title check).
      4. Without ids, the normalized titles must be identical AND both years
         known and within one year (a remake or a same-named film of another
         decade stays separate).

    Episodes are matched on (show, season, episode) with the numbers required to
    be present and strictly positive, so a season 0 special, an unknown number or
    a differently-numbered cut never collapses into another episode.

    Header-only, no borealis/curl (tests/test_aggregate_match.cpp).
*/

#pragma once

#include <cctype>
#include <cstdint>
#include <string>
#include <vector>
#include "api/media/types.hpp"

namespace aggregate {

/// Which side of the library an item belongs to, for matching purposes.
enum class TitleKind { Other, Movie, Show };

inline TitleKind kindOf(const std::string& type) {
    if (type == media::mediaTypeMovie) return TitleKind::Movie;
    if (type == media::mediaTypeShow) return TitleKind::Show;
    return TitleKind::Other;
}

/// Lowercase, accent-folded, punctuation-free form used for title comparison.
/// Folds the Latin-1/Latin Extended-A accents media servers actually send, turns
/// '&' into "and", drops a leading article and a trailing "(2010)"/"2010".
inline std::string normalizeTitle(const std::string& raw) {
    std::string s;
    s.reserve(raw.size());
    for (size_t i = 0; i < raw.size();) {
        const unsigned char c = (unsigned char)raw[i];
        // UTF-8 accented letters -> ASCII (2-byte sequences only: U+00C0..U+017F)
        if (c == 0xC3 && i + 1 < raw.size()) {
            const unsigned char d = (unsigned char)raw[i + 1];
            char out = 0;
            if (d >= 0x80 && d <= 0x85) out = 'A';        // À..Å
            else if (d == 0x87) out = 'C';                // Ç
            else if (d >= 0x88 && d <= 0x8B) out = 'E';    // È..Ë
            else if (d >= 0x8C && d <= 0x8F) out = 'I';    // Ì..Ï
            else if (d == 0x91) out = 'N';                // Ñ
            else if (d >= 0x92 && d <= 0x96) out = 'O';    // Ò..Ö
            else if (d == 0x99) out = 'U';                // Ù
            else if (d >= 0x9A && d <= 0x9C) out = 'U';    // Ú..Ü
            else if (d == 0x9F) out = 's';                // ß
            else if (d >= 0xA0 && d <= 0xA5) out = 'a';    // à..å
            else if (d == 0xA7) out = 'c';                // ç
            else if (d >= 0xA8 && d <= 0xAB) out = 'e';    // è..ë
            else if (d >= 0xAC && d <= 0xAF) out = 'i';    // ì..ï
            else if (d == 0xB1) out = 'n';                // ñ
            else if (d >= 0xB2 && d <= 0xB6) out = 'o';    // ò..ö
            else if (d == 0xB9) out = 'u';                // ù
            else if (d >= 0xBA && d <= 0xBC) out = 'u';    // ú..ü
            else if (d == 0xBF) out = 'y';                // ÿ
            if (out) {
                s += (char)std::tolower((unsigned char)out);
                i += 2;
                continue;
            }
        }
        if (c == '&') {
            s += " and ";
            ++i;
            continue;
        }
        if (std::isalnum(c)) {
            s += (char)std::tolower(c);
        } else {
            s += ' ';
        }
        ++i;
    }
    // collapse spaces
    std::string out;
    out.reserve(s.size());
    bool space = false;
    for (char c : s) {
        if (c == ' ') {
            space = true;
            continue;
        }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    // trailing year, with or without parentheses already stripped to spaces
    {
        size_t end = out.size();
        size_t start = end;
        while (start > 0 && std::isdigit((unsigned char)out[start - 1])) --start;
        if (end - start == 4 && start > 0 && out[start - 1] == ' ') out.erase(start - 1);
    }
    // leading article
    for (const char* art : {"the ", "a ", "an ", "le ", "la ", "les ", "un ", "une ", "el ", "los ", "las ", "der ", "die ", "das "}) {
        const std::string a(art);
        if (out.rfind(a, 0) == 0 && out.size() > a.size()) {
            out.erase(0, a.size());
            break;
        }
    }
    return out;
}

/// Provider ids read from a neutral Item. Each backend fills what it knows:
/// Jellyfin/Emby map ProviderIds onto guid ("imdb://tt…") and providerIds,
/// Stremio's guid IS the IMDB id, Plex supplies externals via providerIds.
struct Ids {
    std::string imdb, tmdb, tvdb;
    bool any() const { return !imdb.empty() || !tmdb.empty() || !tvdb.empty(); }
};

inline bool isImdbId(const std::string& s) {
    if (s.size() < 8 || s.size() > 12) return false;
    if (!(s[0] == 't' && s[1] == 't')) return false;
    for (size_t i = 2; i < s.size(); ++i)
        if (!std::isdigit((unsigned char)s[i])) return false;
    return true;
}

/// Adds "imdb:tt…"/"tmdb:1"/"tvdb:2" style pairs found in `text`, in any order
/// Q      (accepts both "imdb:tt1" and "imdb=tt1" and "imdb://tt1").
inline void scanIds(const std::string& text, Ids& ids) {
    auto grab = [&text](const char* prefix, std::string& out) {
        if (!out.empty()) return;
        const std::string p(prefix);
        for (size_t pos = text.find(p); pos != std::string::npos; pos = text.find(p, pos + p.size())) {
            size_t i = pos + p.size();
            while (i < text.size() && (text[i] == ':' || text[i] == '=' || text[i] == '/')) ++i;
            size_t j = i;
            while (j < text.size() && (std::isalnum((unsigned char)text[j]))) ++j;
            if (j > i) {
                std::string v = text.substr(i, j - i);
                if (p == "imdb" && !isImdbId(v)) continue;
                out = v;
                return;
            }
        }
    };
    grab("imdb", ids.imdb);
    grab("tmdb", ids.tmdb);
    grab("tvdb", ids.tvdb);
}

/// Extracts the ids an Item carries. Order matters: the explicit providerIds
/// field first (Plex/Emby), then guid, then a bare IMDB id inside the opaque
/// ratingKey (Stremio encodes "movie:tt0111161").
inline Ids idsOf(const media::Item& it) {
    Ids ids;
    if (!it.providerIds.empty()) scanIds(it.providerIds, ids);
    if (!it.guid.empty()) scanIds(it.guid, ids);
    if (ids.imdb.empty() && isImdbId(it.guid)) ids.imdb = it.guid;
    if (!it.ratingKey.empty() && ids.imdb.empty()) {
        // Stremio: "movie:tt0111161" / "series:tt0903747" / "series:tt0903747:1:2"
        const size_t colon = it.ratingKey.find(':');
        if (colon != std::string::npos) {
            const std::string rest = it.ratingKey.substr(colon + 1);
            const size_t next = rest.find(':');
            const std::string head = next == std::string::npos ? rest : rest.substr(0, next);
            if (isImdbId(head)) ids.imdb = head;
        }
    }
    return ids;
}

/// The comparison key of one title row.
struct TitleKey {
    TitleKind kind = TitleKind::Other;
    std::string norm;  // normalizeTitle()
    int64_t year = 0;
    Ids ids;
    bool idMatched = false;  // ids on both sides agreed (match without a title check)

    bool usable() const { return kind != TitleKind::Other && (!norm.empty() || ids.any()); }
};

inline TitleKey keyOf(const media::Item& it) {
    TitleKey k;
    k.kind = kindOf(it.type);
    k.norm = normalizeTitle(it.title);
    k.year = it.year;
    k.ids = idsOf(it);
    return k;
}

/// True when both sides name the same provider id and the values differ: a hard
/// veto, even if the titles look alike (a Stremio "tt…" row and a Jellyfin row
/// of another film that happens to share a name).
inline bool idsConflict(const Ids& a, const Ids& b) {
    if (!a.imdb.empty() && !b.imdb.empty() && a.imdb != b.imdb) return true;
    if (!a.tmdb.empty() && !b.tmdb.empty() && a.tmdb != b.tmdb) return true;
    if (!a.tvdb.empty() && !b.tvdb.empty() && a.tvdb != b.tvdb) return true;
    return false;
}

/// Both sides name the same provider id with the same value.
inline bool idsAgree(const Ids& a, const Ids& b) {
    if (!a.imdb.empty() && a.imdb == b.imdb) return true;
    if (!a.tmdb.empty() && a.tmdb == b.tmdb) return true;
    if (!a.tvdb.empty() && a.tvdb == b.tvdb) return true;
    return false;
}

/// Conservative same-title test (see the rules at the top of the file).
inline bool sameTitle(const TitleKey& a, const TitleKey& b) {
    if (a.kind != b.kind || a.kind == TitleKind::Other) return false;
    if (idsConflict(a.ids, b.ids)) return false;
    if (idsAgree(a.ids, b.ids)) return true;
    if (a.norm.empty() || a.norm != b.norm) return false;
    if (a.year <= 0 || b.year <= 0) return false;  // no year: too risky without ids
    const int64_t d = a.year > b.year ? a.year - b.year : b.year - a.year;
    return d <= 1;
}

/// Same episode slot: both episodes, same season and episode numbers, numbers
/// known and positive. Season 0 (specials) only ever matches season 0.
inline bool sameEpisodeSlot(const media::Item& a, const media::Item& b) {
    if (a.type != media::mediaTypeEpisode || b.type != media::mediaTypeEpisode) return false;
    if (a.parentIndex != b.parentIndex) return false;
    if (a.index <= 0 || b.index <= 0) return false;
    if (a.index != b.index) return false;
    return true;
}

}  // namespace aggregate
