/*
    PS4flix — Sources (SRC-01).

    One screen, reachable from Settings, that makes the household's connections
    manageable without editing files: every configured source shows its provider
    badge, name and live connection state (from SourceStatusBoard, i.e. the
    source's own API), the plain-language reason when it failed, and how many
    libraries it contributes.

    Controller-first, mirroring the sidebar manager so nothing new has to be
    learned:
      A        grab / drop the focused row (reorder)
      D-pad ▲▼ move the grabbed row (the order is persisted and becomes the
               routing preference: merged-row owner, autoplay, download fallback)
      Y        enable / disable the focused source (persisted; the backend is
               rebuilt so playback and routing stop using it at once, and the
               open library reloads from the AppConfig signal)
      X        retry the focused source when it is in error (no X on a healthy
               row; it never switches a disabled source on — that is Y)
      LB       refresh every source
      B        back (host)

    No web view, no companion process: the screen writes the same AppConfig
    settings JSON the rest of the app uses, keyed by the existing server ids.
*/

#pragma once

#include <borealis.hpp>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "api/source_status.hpp"

class SourcesManager : public brls::Box {
public:
    SourcesManager();
    ~SourcesManager() override;

    brls::View* getDefaultFocus() override;

    // --- called by the rows ---
    bool isGrabbed(int index) const { return this->grabbedIndex == index; }
    bool anyGrabbed() const { return this->grabbedIndex >= 0; }
    void toggleGrab(int index);
    void moveGrabbed(int delta);
    void toggleEnabled(int index);
    void refreshOne(int index);
    void refreshAll();
    /// D-pad focus reaches a row: remember it so a probe answering mid-screen
    /// does not pull the user back to the top.
    void noteFocus(int index);

private:
    void reload();    // snapshot from the board + rebuild rows
    void rebuild();   // rows only (keeps the working order)
    void scheduleRebuild();  // rebuild next frame, never inside a row action
    void commitOrder();

    std::vector<SourceStatus> statuses;
    int grabbedIndex = -1;
    int pendingFocus = -1;  // -1 until the first rebuild picks the routing-preferred usable source
    bool live = false;
    bool rebuildQueued = false;
    std::shared_ptr<std::atomic_bool> alive = std::make_shared<std::atomic_bool>(true);
    brls::Event<>::Subscription sub {};
    brls::Event<brls::KeyState>::Subscription keySub {};

    brls::Box* rowsBox = nullptr;
    brls::Label* desc = nullptr;
    brls::View* focusTarget = nullptr;
};
