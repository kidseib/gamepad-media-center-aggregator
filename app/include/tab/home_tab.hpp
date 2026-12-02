/*
    Copyright 2023 dragonflylee
*/

#pragma once

#include <view/auto_tab_frame.hpp>
#include <view/presenter.hpp>
#include "utils/load_watchdog.hpp"
#include "api/aggregate/match.hpp"
#include <chrono>
#include <memory>

class RecylingVideo;
class LoadingSpinner;
class ResumeDataSource;

class HomeTab : public AttachedView, public Presenter {
public:
    HomeTab();
    ~HomeTab() override;

    void onCreate() override;

    void doRequest() override;

    static brls::View* create();

private:
    void doResume(RecylingVideo* row);
    /// Gives the Continue Watching row its shows' episodes: the cards get their episode titles,
    /// and a finished episode's card becomes the next episode. Shows the backend keeps apply at
    /// once; the others are asked one at a time.
    void fillEpisodes(RecylingVideo* row, ResumeDataSource* source);
    void doHubs();
    using HomeRows = std::vector<std::pair<std::string, RecylingVideo*>>;
    HomeRows showHubs(const std::vector<media::Hub>& hubs, bool final = false);
    void tryRestoreFocus(RecylingVideo* preferred = nullptr);
    HomeRows provisionalRows;
    std::vector<std::pair<aggregate::TitleKey, std::string>> provisionalPosters;
    std::shared_ptr<bool> previewLifetime;

    // set when a refresh destroys the focused row (e.g. after closing the
    // player): the first rebuilt row takes the focus back so the user can
    // see where it landed
    bool restoreFocus = false;
    size_t loadGeneration = 0;

    /// Reloads Home when the Sources screen switches a source off/on or moves
    /// it: rows of a switched-off source leave the library the user is on.
    brls::Event<>::Subscription sourcesSub {};
    bool sourcesSubscribed = false;

    LoadingSpinner* spinner = nullptr;  // centered overlay while hubs load
    /// Ends the spinner if the hub callbacks never arrive (see load_watchdog.hpp).
    ui::LoadWatchdog watchdog;
    std::chrono::steady_clock::time_point hubsStart;
    // offline empty state: added to the tab root (definite height) with the
    // scroll hidden, so it centers — a grow child of the scroll content would
    // be measured with an indefinite height and stay top-aligned
    brls::View* offlineEmpty = nullptr;

    BRLS_BIND(brls::Box, boxHome, "home/box");
    BRLS_BIND(brls::ScrollingFrame, scroll, "home/scroll");
};
