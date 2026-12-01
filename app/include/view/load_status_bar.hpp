/*
    PS4flix — the on-screen loading diagnostics line.

    Pinned above the footer, over the content area, with absolute positioning so
    it takes no space in any layout and cannot shift a row, a grid or the focus
    path. It shows the stage, the providers, the elapsed time and the deadline
    that fired, which is what makes a screenshot self-evidencing.
*/

#pragma once

#include <borealis.hpp>

namespace ui {

/// Adds the diagnostics line to `parent` (the activity's content box), inset past
/// the sidebar. Returns the view for tests; safe to ignore.
brls::View* attachLoadStatusBar(brls::Box* parent, float leftInset);

}  // namespace ui
