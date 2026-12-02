/*
    PS4flix — may this source be switched off? (SRC-01)

    Two different rules protect the household:
      * keeping at least one source enabled at all;
      * keeping a source that can answer when the row being removed might be
        the last one that can.

    This is a pure function over SourceStatus values so the Sources screen and
    the L0 test use exactly one decision. It never probes, reads config, or
    touches the UI.
*/

#pragma once

#include <cstddef>
#include <vector>

#include "api/source_state.hpp"

namespace source_guard {

enum class Verdict {
    Allow,          ///< safe to switch this source off
    LastSourceOn,   ///< no other enabled source would remain
    LastConnected,  ///< this row could answer and no other source is connected
};

/// Decide whether `index` may be disabled.
///
/// - No other enabled source remains -> LastSourceOn, regardless of this row's
///   state (an Error row is still the last thing that could come back).
/// - Removing a Connected row, or one still Checking/Unknown, is refused when
///   no other source is Connected -> LastConnected.
/// - An Error row may go while another source stays enabled: it has already
///   failed, so it is not the live fallback.
/// - An out-of-range index or an already disabled row is a no-op -> Allow.
inline Verdict evaluate(const std::vector<SourceStatus>& statuses, std::size_t index) {
    if (index >= statuses.size() || !statuses[index].enabled) return Verdict::Allow;

    bool otherOn = false;
    bool otherConnected = false;
    for (std::size_t i = 0; i < statuses.size(); ++i) {
        if (i == index) continue;
        const SourceStatus& other = statuses[i];
        if (!other.enabled) continue;
        otherOn = true;
        if (other.state == SourceStatus::State::Connected) otherConnected = true;
    }
    if (!otherOn) return Verdict::LastSourceOn;

    const auto state = statuses[index].state;
    const bool mightAnswer = state == SourceStatus::State::Connected ||
                             state == SourceStatus::State::Probing ||
                             state == SourceStatus::State::Unknown;
    if (mightAnswer && !otherConnected) return Verdict::LastConnected;
    return Verdict::Allow;
}

}  // namespace source_guard
