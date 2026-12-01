/*
    PS4flix — the on-screen loading diagnostics line (see load_status_bar.hpp).

    Deliberately a plain Label over the content, pinned with absolute position:
    no XML change, no layout space, no new focus target. A capture of a stalled
    Home therefore shows the stage, the providers and the elapsed time, which is
    the evidence a log alone cannot carry off a console.
*/

#include "view/load_status_bar.hpp"

#include "utils/load_status.hpp"

namespace {

class LoadStatusBar : public brls::Box {
public:
    LoadStatusBar() {
        this->setPositionType(brls::PositionType::ABSOLUTE);
        this->setAxis(brls::Axis::ROW);
        this->setAlignItems(brls::AlignItems::CENTER);
        // A dark chip behind the text: the line has to stay readable over poster
        // art as well as over the empty backplate of a failed Home.
        this->setBackgroundColor(nvgRGBA(10, 12, 16, 190));
        this->setCornerRadius(6);
        this->setPadding(4, 10, 4, 10);

        this->label = new brls::Label();
        this->label->setFontSize(16.f);
        this->addView(this->label);

        this->subscription = ui::LoadStatus::instance().subscribe([this]() { this->refresh(); });
        this->refresh();
    }

    ~LoadStatusBar() override { ui::LoadStatus::instance().unsubscribe(this->subscription); }

private:
    void refresh() {
        auto& status = ui::LoadStatus::instance();
        this->label->setText(status.text());
        NVGcolor color = nvgRGBA(196, 203, 214, 255);  // muted
        switch (status.tone()) {
            case ui::LoadStatus::Tone::Warning: color = nvgRGBA(250, 200, 90, 255); break;
            case ui::LoadStatus::Tone::Error: color = nvgRGBA(255, 126, 126, 255); break;
            case ui::LoadStatus::Tone::Neutral: break;
        }
        this->label->setTextColor(color);
    }

    brls::Label* label = nullptr;
    int subscription = 0;
};

}  // namespace

namespace ui {

brls::View* attachLoadStatusBar(brls::Box* parent, float leftInset) {
    if (!parent) return nullptr;
    auto* bar = new LoadStatusBar();
    bar->setPositionLeft(leftInset);
    // Clear of the footer (the applet frame's content box is full height, so a
    // few pixels above the bottom edge lands behind the button hints).
    bar->setPositionBottom(116);
    parent->addView(bar);
    return bar;
}

}  // namespace ui
