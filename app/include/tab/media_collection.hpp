/*
    Copyright 2023 dragonflylee
*/

#pragma once

#include <string>
#include <utility>
#include <vector>

#include <view/auto_tab_frame.hpp>
#include "utils/load_watchdog.hpp"

namespace media {
struct GridQuery;
}

class RecyclingGrid;
class MediaFilter;

class MediaCollection : public AttachedView {
public:
    /// @param itemId section key OR collection ratingKey
    /// @param itemType Plex type: "movie" | "show" | "photo" | "collection"
    /// @param genresId Plex genre key (genre= filter)
    /// @param title library display name (library mode only): replaces the
    ///        first tab's "Accueil" label with the library's own name; empty
    ///        keeps "Accueil"
    explicit MediaCollection(const std::string& itemId, const std::string& itemType = "",
        const std::string& genresId = "", const std::string& title = "");
    ~MediaCollection() override;

    brls::View* getDefaultFocus() override;

    /// only called in sidebar tab mode (createAttachedView)
    void onCreate() override;

    static void clearPref() { customPrefs.clear(); }

private:
    BRLS_BIND(RecyclingGrid, recycler, "media/series");
    BRLS_BIND(AutoTabFrame, tabFrame, "media/tabFrame");

    /// labels of the scrolled header, collection mode only
    /// (xml/view/grid_header.xml, owned by the grid via setHeaderView)
    brls::Label* labelTitle = nullptr;
    brls::Label* labelMeta = nullptr;

    void doRequest();
    void reload();

    /// collection mode header title: the constructor only receives the
    /// ratingKey -> GET /library/metadata/{itemId}
    void doMetadata();
    /// "N items · X h YY" — duration omitted if unknown, label hidden if N <= 0
    void updateMeta(int64_t count, int64_t durationMs);

    void loadFilter();
    void saveFilter();
    /// Multi-source grid only: the source picker and the diagnostics notice.
    bool combinedSection() const;
    std::vector<std::pair<std::string, std::string>> sourceFilterOptions() const;
    /// Display name of the active source scope ("" when all sources). Used by
    /// the persistent status line, so the filter is visible without opening Y.
    std::string sourceScopeLabel(const std::string& id) const;
    std::string validSourceFilter(const std::string& id) const;
    std::string savedSourceId() const;
    std::string coverageNote(const media::GridQuery& q) const;
    void openFilter();

    std::string itemId;
    /// SRC-02: stable AppServer id this grid is scoped to ("" = all sources).
    /// Per screen, so a filter set on Movies never follows the user to Shows.
    std::string sourceFilter;
    std::string genresId;
    std::string itemType;
    size_t pageSize;
    size_t startIndex;
    size_t loadGeneration = 0;
    bool pagePending = false;
    /// A source change wipes the grid while the user is on a cell; keep the
    /// controller on the rebuilt grid instead of dropping it to the sidebar.
    bool restoreFocus = false;
    /// Ends the loading skeleton if the first page never arrives.
    ui::LoadWatchdog watchdog;

    static std::map<std::string, std::string> customPrefs;

    /// Reloads the grid when Sources switches a source off/on or moves it, so a
    /// disabled source's rows disappear without reopening the tab.
    brls::Event<>::Subscription sourcesSub {};
    /// Rebinds cards when the poster-badge setting changes (no refetch).
    brls::Event<>::Subscription badgesSub {};
};

/// Stremio library section (Films / Séries): the type's catalogs become the
/// sub-tabs (Populaires / Nouveautés / À la une / Public Domain…), plus a Genres
/// tab. Used instead of MediaCollection when the backend exposes sectionTabs().
/// Kept separate so the Plex/Jellyfin MediaCollection path is untouched.
class StremioCatalogs : public AttachedView {
public:
    StremioCatalogs(const std::string& sectionKey, const std::string& sectionType);

    brls::View* getDefaultFocus() override;

private:
    BRLS_BIND(AutoTabFrame, tabFrame, "stremio/tabFrame");
    std::string sectionKey;
    std::string sectionType;
};
