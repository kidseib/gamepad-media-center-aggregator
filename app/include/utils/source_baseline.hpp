/*
    PS4flix — the frozen legacy source-id baseline marker.

    The first source-keyed format must remember the BROWSABLE order that old
    "agg:<index>:…" ids used. That order is saved once and marked with
    "browsable"; the marker is read during AppConfig::init(), before any Cinema
    preference exists, so `setting` can still be null JSON. This helper is the
    one null-safe read of that marker and is pure enough to pin in L0.
*/

#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace source_baseline {

inline constexpr const char* kOrderKey = "cinema_source_id_baseline_order";
inline constexpr const char* kBrowsable = "browsable";

/// True only when the settings object carries the frozen browsable-order
/// marker. Null, arrays, a missing key and any other value are all "not frozen"
/// and must rebuild the baseline once.
inline bool isFrozenBrowsable(const nlohmann::json& setting) {
    if (!setting.is_object()) return false;
    auto it = setting.find(kOrderKey);
    return it != setting.end() && it->is_string() && it->get<std::string>() == kBrowsable;
}

}  // namespace source_baseline
