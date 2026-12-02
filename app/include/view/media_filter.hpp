//
// Copyright 2023 dragonflylee
//

#pragma once

#include <string>
#include <utility>
#include <vector>

#include <borealis.hpp>

class MediaFilter : public brls::Box {
public:
    MediaFilter();
    ~MediaFilter() override;

    bool isTranslucent() override { return true; }

    brls::VoidEvent* getEvent() { return &this->event; }

    /// Adds the combined library's "Source" selector (SRC-02). `sources` is
    /// (stable AppServer id, display name); "All sources" is prepended. Called
    /// only for a unified grid, so a single library keeps the exact old dialog.
    void enableSourceFilter(const std::vector<std::pair<std::string, std::string>>& sources, const std::string& selectedId);

    /// Stable id of the source the user picked ("" = all sources). Owned by
    /// the screen that opened the dialog, read back on its event.
    inline static std::string selectedSourceId;

    inline static int selectedSort = 1;
    inline static int selectedOrder = 1;
    inline static bool selectedUnplayed = false;

    /// Plex sort fields, aligned with the selector labels;
    /// descending order = ":desc" suffix
    inline static std::string sortList[] = {
        "titleSort",
        "addedAt",
        "lastViewedAt",
        "originallyAvailableAt",
        "viewCount",
        "rating",
        "random",
    };

private:
    BRLS_BIND(brls::Box, cancel, "filter/cancel");
    BRLS_BIND(brls::SelectorCell, sortBy, "media/sort/by");
    BRLS_BIND(brls::SelectorCell, sortOrder, "media/sort/order");
    BRLS_BIND(brls::Box, sourceBox, "media/filter/source/box");
    BRLS_BIND(brls::SelectorCell, sourceCell, "media/filter/source");
    BRLS_BIND(brls::BooleanCell, filterUnplayed, "media/filter/unplayed");

    inline static int selectedSource = 0;

    brls::VoidEvent event;
};