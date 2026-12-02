/*
    PS4flix — one persistent line of loading diagnostics.

    The 2.2.1 watchdogs ended a stalled loader and logged it, but on a console the
    log is not readable without FTP and a toast disappears. This keeps the last
    loading outcome on screen, so a captured frame (or a user) can tell "Home is
    slow because one of two sources never answered" from "Home is frozen".

    Warnings are sticky per stage: when one provider is silent, the aggregate
    deadline reports it, the row still renders the rows that did arrive, and the
    success callback that follows must not wipe the warning away. A new load of
    the same stage clears it.

    Thread-safe: producers run on worker threads (the fan-out deadline) and on the
    UI thread; every update is applied on the UI thread through brls::sync.
*/

#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>

#include "api/aggregate/source_badges.hpp"
#include "utils/config.hpp"

namespace ui {

class LoadStatus {
public:
    enum class Tone { Neutral, Warning, Error };

    static LoadStatus& instance() {
        static LoadStatus s;
        return s;
    }

    /// "Home" / "Movies" / "Shows" / "Library" — the stage being loaded.
    void begin(const std::string& stage, const std::string& detail) {
        apply(stage, detail, Tone::Neutral, true);
    }

    /// A stage finished (rows drawn, or an error). A recent warning for the same
    /// stage survives: the aggregate deadline usually reports before the partial
    /// result it then delivers.
    void done(const std::string& stage, const std::string& detail, Tone tone = Tone::Neutral) {
        apply(stage, detail, tone, false);
    }

    void warn(const std::string& stage, const std::string& detail) {
        apply(stage, detail, Tone::Warning, false);
    }

    void fail(const std::string& stage, const std::string& detail) {
        apply(stage, detail, Tone::Error, false);
    }

    void clear() { apply("", "", Tone::Neutral, true); }

    std::string text() {
        std::lock_guard<std::mutex> lock(m_);
        return text_;
    }

    Tone tone() {
        std::lock_guard<std::mutex> lock(m_);
        return tone_;
    }

    /// Listeners run on the UI thread. Returns an id for unsubscribe().
    int subscribe(std::function<void()> cb) {
        std::lock_guard<std::mutex> lock(m_);
        subs_.push_back({nextId_++, std::move(cb)});
        return subs_.back().first;
    }

    void unsubscribe(int id) {
        std::lock_guard<std::mutex> lock(m_);
        for (auto it = subs_.begin(); it != subs_.end(); ++it) {
            if (it->first == id) {
                subs_.erase(it);
                return;
            }
        }
    }

private:
    using Clock = std::chrono::steady_clock;

    void apply(const std::string& stage, const std::string& detail, Tone tone, bool restart) {
        brls::sync([this, stage, detail, tone, restart]() {
            std::vector<std::function<void()>> copy;
            {
                std::lock_guard<std::mutex> lock(m_);
                if (restart) {
                    warned_ = false;
                } else if (tone != Tone::Neutral && !stage.empty()) {
                    warned_ = true;
                    warnedStage_ = stage;
                    warnedAt_ = Clock::now();
                    // a warning never hides behind the neutral result that follows it
                    if (tone == Tone::Warning) tone_ = Tone::Warning;
                }
                const bool sticky = !restart && tone == Tone::Neutral && warned_ && warnedStage_ == stage &&
                                    Clock::now() - warnedAt_ < std::chrono::seconds(20);
                if (!sticky) {
                    text_ = stage.empty() ? std::string() : stage + "  ·  " + detail;
                    tone_ = tone;
                }
                copy.reserve(subs_.size());
                for (auto& s : subs_) copy.push_back(s.second);
            }
            for (auto& cb : copy)
                if (cb) cb();
        });
    }

    std::mutex m_;
    std::string text_ = "Starting";
    Tone tone_ = Tone::Neutral;
    bool warned_ = false;
    std::string warnedStage_;
    Clock::time_point warnedAt_{};
    std::vector<std::pair<int, std::function<void()>>> subs_;
    int nextId_ = 1;
};

/// "0.4 s" for a line that reports how long a stage took.
inline std::string secondsSince(std::chrono::steady_clock::time_point started) {
    const double secs =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f s", secs);
    return buf;
}

/// "Mock Jellyfin" / "Mock Jellyfin + Dead Server" / "2 sources" — who is being
/// asked, for the diagnostics line and the logs. A source the household switched
/// off, or one that cannot answer for lack of a URL/token, is not being asked;
/// Classic mode has one active backend and names only that server.
inline std::string sourceSummary() {
    const auto& cfg = AppConfig::instance();
    const auto& servers = cfg.getServers();
    if (servers.empty()) return "no source";
    auto nameOf = [](const AppServer& s) { return s.name.empty() ? s.id : s.name; };
    auto refOf = [&nameOf](const AppServer& s) {
        return media::SourceRef{s.id, nameOf(s), s.type, s.urls.empty() ? std::string() : s.urls.front()};
    };
    std::vector<media::SourceRef> active;
    if (!cfg.unifiedLibrary()) {
        const auto& activeId = cfg.getUser().server_id;
        for (const auto& s : servers)
            if (s.id == activeId) return nameOf(s);
    } else {
        const auto disabled = cfg.disabledSources();
        for (const auto& s : servers)
            if (std::find(disabled.begin(), disabled.end(), s.id) == disabled.end() && cfg.sourceUsable(s))
                active.push_back(refOf(s));
    }
    if (active.empty()) return "no source on";
    if (active.size() > 2) return std::to_string(active.size()) + " sources";
    std::string out;
    for (const auto& ref : active) {
        if (!out.empty()) out += " + ";
        // Duplicate display names must stay distinguishable here too: this is
        // the status/diagnostic line the duplicate-name capture renders.
        const std::string label = aggregate::sourceLabelForId(active, ref.id);
        out += label.empty() ? ref.id : label;
    }
    return out;
}

}  // namespace ui
