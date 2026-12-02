/*
    PS4flix — Sources (see view/sources_manager.hpp).
*/

#include "view/sources_manager.hpp"

#include "utils/config.hpp"

using namespace brls::literals;  // for _i18n (host hints)

namespace {

NVGcolor mix(NVGcolor a, NVGcolor b, float t) {
    NVGcolor c;
    for (int i = 0; i < 4; i++) c.rgba[i] = a.rgba[i] * (1.f - t) + b.rgba[i] * t;
    return c;
}

NVGcolor brandColor(const std::string& type) {
    if (type == "jellyfin") return nvgRGBA(0, 164, 220, 255);
    if (type == "emby") return nvgRGBA(82, 181, 75, 255);
    if (type == "plex") return nvgRGBA(229, 160, 13, 255);
    if (type == "stremio") return nvgRGBA(123, 91, 245, 255);
    return nvgRGBA(120, 120, 130, 255);
}

const char* stateText(SourceStatus::State s) {
    switch (s) {
        case SourceStatus::State::Connected: return "Connected";
        case SourceStatus::State::Error: return "Error";
        case SourceStatus::State::Disabled: return "Disabled";
        case SourceStatus::State::Probing: return "Checking…";
        case SourceStatus::State::Unknown: break;
    }
    return "Not checked";
}

NVGcolor stateColor(SourceStatus::State s, NVGcolor accent, NVGcolor grey) {
    switch (s) {
        case SourceStatus::State::Connected: return nvgRGBA(86, 196, 120, 255);
        case SourceStatus::State::Error: return nvgRGBA(232, 104, 92, 255);
        case SourceStatus::State::Disabled: return grey;
        case SourceStatus::State::Probing: return accent;
        case SourceStatus::State::Unknown: break;
    }
    return grey;
}

std::string detailFor(const SourceStatus& s) {
    switch (s.state) {
        case SourceStatus::State::Connected:
            if (s.type == "stremio")
                return s.libraries == 1 ? "1 add-on loaded" : std::to_string(s.libraries) + " add-ons loaded";
            return s.libraries == 1 ? "1 library" : std::to_string(s.libraries) + " libraries";
        case SourceStatus::State::Error: return s.error;
        case SourceStatus::State::Disabled: return "Off: not browsed, not played, not used for downloads.";
        case SourceStatus::State::Probing: return "Contacting the source…";
        case SourceStatus::State::Unknown: return "Not checked yet.";
    }
    return "Not checked yet.";
}

const std::string sourcesXML = R"xml(
    <brls:Box
        axis="column"
        grow="1"
        justifyContent="flexStart"
        alignItems="center"
        paddingTop="36"
        paddingLeft="30"
        paddingRight="30"
        paddingBottom="16">

        <brls:Label
            fontSize="30"
            text="Sources"
            marginBottom="4" />

        <brls:Label
            id="sources/desc"
            fontSize="15"
            horizontalAlign="center"
            text="Every connection the library uses. A is move, Y is on/off, X retries a source in error, LB checks all."
            marginBottom="20" />

        <brls:ScrollingFrame
            width="100%"
            grow="1">
            <brls:Box
                width="100%"
                axis="column"
                alignItems="center"
                paddingTop="4"
                paddingBottom="20">
                <brls:Box
                    id="sources/rows"
                    width="760"
                    axis="column" />
            </brls:Box>
        </brls:ScrollingFrame>

    </brls:Box>
)xml";

/// One source: provider badge, name, live state + detail, on/off tag.
class SourceRow : public brls::Box {
public:
    SourceRow(SourcesManager* mgr, int index, const SourceStatus& s) : mgr(mgr), index(index), status(s) {
        auto theme = brls::Application::getTheme();
        this->accent = theme.getColor("color/app");
        this->surface = theme.getColor("color/surface");
        this->text = theme.getColor("brls/text");
        this->grey = theme.getColor("font/grey");

        this->setAxis(brls::Axis::ROW);
        this->setWidthPercentage(100);
        this->setHeight(78);
        this->setCornerRadius(12);
        this->setMarginBottom(8);
        this->setPaddingLeft(16);
        this->setPaddingRight(18);
        this->setAlignItems(brls::AlignItems::CENTER);
        this->setFocusable(true);
        this->setHideHighlight(true);

        // provider badge
        this->badge = new brls::Box();
        this->badge->setWidth(104);
        this->badge->setHeight(30);
        this->badge->setCornerRadius(15);
        this->badge->setMarginRight(16);
        this->badge->setJustifyContent(brls::JustifyContent::CENTER);
        this->badge->setAlignItems(brls::AlignItems::CENTER);
        this->badge->setBackgroundColor(brandColor(s.type));
        auto* badgeText = new brls::Label();
        badgeText->setText(SourceStatusBoard::providerLabel(s.type));
        badgeText->setFontSize(12);
        badgeText->setTextColor(nvgRGBA(255, 255, 255, 235));
        this->badge->addView(badgeText);
        this->addView(this->badge);

        // name over state/detail
        auto* texts = new brls::Box();
        texts->setAxis(brls::Axis::COLUMN);
        texts->setGrow(1.f);
        texts->setJustifyContent(brls::JustifyContent::CENTER);
        this->name = new brls::Label();
        this->name->setText(s.name.empty() ? SourceStatusBoard::providerLabel(s.type) : s.name);
        this->name->setFontSize(19);
        texts->addView(this->name);
        this->detail = new brls::Label();
        this->detail->setText(s.state == SourceStatus::State::Error ? detailFor(s) + "  ·  X to retry" : detailFor(s));
        this->detail->setFontSize(13);
        this->detail->setTextColor(stateColor(s.state, this->accent, this->grey));
        this->detail->setMarginTop(2);
        texts->addView(this->detail);
        this->addView(texts);

        // state chip + ON/OFF tag
        auto* right = new brls::Box();
        right->setAxis(brls::Axis::COLUMN);
        right->setAlignItems(brls::AlignItems::FLEX_END);
        right->setJustifyContent(brls::JustifyContent::CENTER);
        this->state = new brls::Label();
        this->state->setText(stateText(s.state));
        this->state->setFontSize(13);
        this->state->setTextColor(stateColor(s.state, this->accent, this->grey));
        right->addView(this->state);
        this->tag = new brls::Label();
        this->tag->setText(s.enabled ? "ON" : "OFF");
        this->tag->setFontSize(13);
        this->tag->setMarginTop(2);
        this->tag->setTextColor(s.enabled ? this->accent : this->grey);
        right->addView(this->tag);
        this->addView(right);

        bool grabbed = mgr->isGrabbed(index);
        this->registerAction(
            grabbed ? "Drop" : "Move", brls::BUTTON_A, [mgr, index](brls::View*) {
                mgr->toggleGrab(index);
                return true;
            });
        this->registerAction("On / Off", brls::BUTTON_Y, [mgr, index](brls::View*) {
            if (mgr->anyGrabbed()) return true;  // no state change mid-move
            mgr->toggleEnabled(index);
            return true;
        });
        // Retry is an error affordance, not an always-present Check action:
        // a healthy row has no X at all (LB refreshes every source).
        if (s.state == SourceStatus::State::Error) {
            this->registerAction("Retry", brls::BUTTON_X, [mgr, index](brls::View*) {
                mgr->refreshOne(index);
                return true;
            });
        }
        this->registerAction("Refresh all", brls::BUTTON_LB, [mgr](brls::View*) {
            mgr->refreshAll();
            return true;
        });
        this->registerAction(
            "", brls::BUTTON_NAV_UP,
            [mgr, index](brls::View*) {
                if (!mgr->isGrabbed(index)) return false;  // normal navigation
                mgr->moveGrabbed(-1);
                return true;
            },
            true, true);
        this->registerAction(
            "", brls::BUTTON_NAV_DOWN,
            [mgr, index](brls::View*) {
                if (!mgr->isGrabbed(index)) return false;
                mgr->moveGrabbed(1);
                return true;
            },
            true, true);

        // touch: tap toggles the source (A grab, Y on/off are gamepad-only)
        this->addGestureRecognizer(new brls::TapGestureRecognizer(this, [mgr, index]() {
            if (mgr->anyGrabbed()) return;
            mgr->toggleEnabled(index);
        }));

        this->applyVisual(false);
    }

    void onFocusGained() override {
        brls::Box::onFocusGained();
        this->mgr->noteFocus(this->index);
        this->applyVisual(true);
    }
    void onFocusLost() override {
        brls::Box::onFocusLost();
        this->applyVisual(false);
    }

private:
    void applyVisual(bool focused) {
        const bool grabbed = this->mgr->isGrabbed(this->index);
        const bool lift = focused || grabbed;
        const float tint = grabbed ? 0.30f : (focused ? 0.20f : 0.f);
        this->setBackgroundColor(tint > 0 ? mix(this->surface, this->accent, tint) : nvgRGBA(0, 0, 0, 0));
        this->setBorderColor(grabbed ? nvgRGBA(255, 196, 64, 255) : this->accent);
        this->setBorderThickness(grabbed ? 3.f : (focused ? 2.f : 0.f));
        this->setShadowType(lift ? brls::ShadowType::GENERIC : brls::ShadowType::NONE);
        this->setShadowVisibility(lift);
        // disabled sources stay readable but visibly out of play
        this->setAlpha((!this->status.enabled && !lift) ? 0.55f : 1.f);
        this->name->setTextColor(lift ? this->accent : this->text);
        if (grabbed) this->detail->setText("Moving: D-pad up/down, A to drop");
    }

    SourcesManager* mgr;
    int index;
    SourceStatus status;

    NVGcolor accent {}, surface {}, text {}, grey {};
    brls::Box* badge = nullptr;
    brls::Label* name = nullptr;
    brls::Label* detail = nullptr;
    brls::Label* state = nullptr;
    brls::Label* tag = nullptr;
};

}  // namespace

SourcesManager::SourcesManager() {
    this->inflateFromXMLString(sourcesXML);

    this->rowsBox = dynamic_cast<brls::Box*>(this->getView("sources/rows"));
    this->desc = dynamic_cast<brls::Label*>(this->getView("sources/desc"));
    if (this->desc) this->desc->setTextColor(brls::Application::getTheme().getColor("font/grey"));

    // The whole screen refreshes as each probe answers, without polling.
    // The board delivers on the UI thread already; rebuilding is deferred to
    // the next frame so a probe never destroys the row the user is on while
    // that row (or its action) is still on the stack.
    this->sub = SourceStatusBoard::instance().changed.subscribe([this]() {
        if (!this->live) return;
        const int keepGrab = this->grabbedIndex;
        this->statuses = SourceStatusBoard::instance().snapshot();
        this->grabbedIndex = keepGrab;
        this->scheduleRebuild();
    });

    // Desktop builds have no gamepad face buttons and the GLFW shim does not
    // map Y, so the same on/off action is available on the Y key. The gamepad
    // action remains the primary one; this only forwards the keyboard event.
    this->keySub = brls::Application::getPlatform()->getInputManager()
                       ->getKeyboardKeyStateChanged()
                       ->subscribe([this](brls::KeyState state) {
                           if (!state.pressed || state.key != brls::BRLS_KBD_KEY_Y || this->isDetached()) return;
                           if (this->anyGrabbed() || this->pendingFocus < 0) return;
                           if (this->pendingFocus < (int)this->statuses.size()) this->toggleEnabled(this->pendingFocus);
                       });

    this->reload();
    this->live = true;
    brls::Logger::info("sources: screen opened with {} row(s)", this->statuses.size());
    SourceStatusBoard::instance().refreshAll();
}

SourcesManager::~SourcesManager() {
    this->live = false;
    *this->alive = false;
    SourceStatusBoard::instance().changed.unsubscribe(this->sub);
    brls::Application::getPlatform()->getInputManager()->getKeyboardKeyStateChanged()->unsubscribe(this->keySub);
}

void SourcesManager::noteFocus(int index) { this->pendingFocus = index; }

void SourcesManager::scheduleRebuild() {
    // Coalesce several probes into one rebuild on the next frame. The token
    // makes a callback that outlives the screen harmless (a destructor cannot
    // be run from inside a row action while this is queued).
    if (this->rebuildQueued) return;
    this->rebuildQueued = true;
    auto alive = this->alive;
    brls::sync([this, alive]() {
        if (!*alive) return;
        this->rebuildQueued = false;
        this->rebuild();
    });
}

void SourcesManager::reload() {
    this->statuses = SourceStatusBoard::instance().snapshot();
    if (this->pendingFocus < 0) {
        // Open on the first source the router prefers: enabled and usable
        // (whether it is currently connected is shown on its row). This is the
        // same display/routing order the unified backend uses.
        this->pendingFocus = 0;
        for (int i = 0; i < (int)this->statuses.size(); i++)
            if (this->statuses[i].enabled && this->statuses[i].usable) {
                this->pendingFocus = i;
                break;
            }
    }
    this->rebuild();
}

void SourcesManager::rebuild() {
    if (!this->rowsBox) return;
    this->rowsBox->clearViews();
    this->focusTarget = nullptr;

    if (this->statuses.empty()) {
        if (this->desc) this->desc->setText("No sources configured yet. Add a server from the profile menu first.");
        auto* empty = new brls::Label();
        empty->setText("No sources configured yet. Add a server from the profile menu first.");
        empty->setFontSize(16);
        empty->setTextColor(brls::Application::getTheme().getColor("font/grey"));
        empty->setMarginTop(40);
        this->rowsBox->addView(empty);
        return;
    }

    int active = 0;
    for (const auto& s : this->statuses)
        if (s.enabled && s.usable) ++active;
    if (this->desc)
        this->desc->setText(std::to_string(active) + " of " + std::to_string(this->statuses.size()) +
                            " sources on. A moves, Y switches on/off, X retries a source in error, LB refreshes all.");

    std::string names;
    for (int i = 0; i < (int)this->statuses.size(); i++) {
        this->rowsBox->addView(new SourceRow(this, i, this->statuses[i]));
        if (!names.empty()) names += " + ";
        names += this->statuses[i].name;
    }
    // The screen can open before the first probe answers, so "opened with" is not
    // how many rows the user ends up seeing. This is the rendered state.
    brls::Logger::info("sources: rendered {} row(s) ({})", this->statuses.size(), names);

    int idx = this->pendingFocus;
    if (idx < 0) idx = 0;
    if (idx >= (int)this->statuses.size()) idx = (int)this->statuses.size() - 1;
    this->focusTarget = this->rowsBox->getChildren()[idx];

    if (this->live && this->focusTarget) brls::Application::giveFocus(this->focusTarget);
}

void SourcesManager::commitOrder() {
    std::vector<std::string> order;
    order.reserve(this->statuses.size());
    for (const auto& s : this->statuses) order.push_back(s.id);
    // Persists in the app's own settings JSON and rebuilds the backend, so the
    // newly topmost source is the one routing prefers now and after a restart.
    AppConfig::instance().setSourceServerOrder(order);
}

void SourcesManager::toggleGrab(int index) {
    this->grabbedIndex = (this->grabbedIndex == index) ? -1 : index;
    this->pendingFocus = index;
    this->scheduleRebuild();
}

void SourcesManager::moveGrabbed(int delta) {
    if (this->grabbedIndex < 0) return;
    const int j = this->grabbedIndex + delta;
    if (j < 0 || j >= (int)this->statuses.size()) return;
    std::swap(this->statuses[this->grabbedIndex], this->statuses[j]);
    this->grabbedIndex = j;
    this->pendingFocus = j;
    this->commitOrder();
    this->scheduleRebuild();
}

void SourcesManager::toggleEnabled(int index) {
    if (index < 0 || index >= (int)this->statuses.size()) return;
    // Copy before any rebuild: refreshAll() below fires the board's changed
    // event, whose subscriber replaces this->statuses and would dangle a
    // reference into the old vector (fmt then read freed bytes).
    const std::string sourceId = this->statuses[index].id;
    const bool disable = this->statuses[index].enabled;
    if (disable) {
        // A connected row may be the household's only working source, and a row
        // still checking may become one; protect either until another source
        // answers. An Error row has already failed, so it may be removed while
        // AppConfig still has another configured source to fall back to.
        const auto state = this->statuses[index].state;
        const bool mightAnswer = state == SourceStatus::State::Connected ||
                                 state == SourceStatus::State::Unknown ||
                                 state == SourceStatus::State::Probing;
        int otherConnected = 0;
        for (int i = 0; i < (int)this->statuses.size(); ++i) {
            if (i == index) continue;
            const auto& other = this->statuses[i];
            if (other.enabled && other.state == SourceStatus::State::Connected) ++otherConnected;
        }
        if (mightAnswer && otherConnected == 0) {
            // A configured but unreachable source is not a fallback: switching
            // this one off would leave only a dead end. Wait for the other
            // source to connect before removing the last working one.
            if (state == SourceStatus::State::Connected)
                brls::Logger::warning("sources: '{}' is the last connected source; keep it", sourceId);
            else
                brls::Logger::warning("sources: '{}' has no other connected source; keep it", sourceId);
            brls::Application::notify("Keep one connected source on. Check the other source first.");
            return;
        }
    }
    if (!AppConfig::instance().setSourceDisabled(sourceId, disable)) {
        // Classic mode's active source and the last usable source refuse the
        // change; reporting "disabled" here would contradict the row still ON.
        brls::Application::notify(disable
                ? "This source has to stay on while the app is using it."
                : "This source could not be switched on.");
        return;
    }
    this->pendingFocus = index;
    // Live state for the new configuration (disabled sources are not probed).
    SourceStatusBoard::instance().refreshAll();
    this->statuses = SourceStatusBoard::instance().snapshot();
    // Deferred: this runs from the focused row's own Y action, and rebuilding
    // rows inline would destroy that row while its callback is still running.
    this->scheduleRebuild();
    brls::Logger::info("sources: '{}' {}", sourceId, disable ? "disabled" : "enabled");
}

void SourcesManager::refreshOne(int index) {
    if (index < 0 || index >= (int)this->statuses.size()) return;
    const SourceStatus& s = this->statuses[index];
    if (!s.enabled) {
        // Checking must not change configuration: a disabled row is only ever
        // switched on with Y, never as a side effect of X.
        brls::Application::notify("This source is off. Press Y to switch it on.");
        return;
    }
    this->pendingFocus = index;
    SourceStatusBoard::instance().refresh(s.id);
    this->statuses = SourceStatusBoard::instance().snapshot();
    this->scheduleRebuild();
}

void SourcesManager::refreshAll() {
    const int keepFocus = this->pendingFocus;
    SourceStatusBoard::instance().refreshAll();
    this->statuses = SourceStatusBoard::instance().snapshot();
    this->pendingFocus = keepFocus;
    this->scheduleRebuild();
}

brls::View* SourcesManager::getDefaultFocus() {
    return this->focusTarget ? this->focusTarget : brls::Box::getDefaultFocus();
}
