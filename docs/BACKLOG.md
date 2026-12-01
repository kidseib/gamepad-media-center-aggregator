# GMCA Cinema — prioritized backlog

Work in small verified increments. The goal is a complete unified media center; a green build alone is not a finished product.

## P0 — Baseline and delivery

- [x] Build and upload Alpha 1 PS4 PKG in CI ([successful run](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46579202083)).
- [ ] BL-001 Physical PS4 baseline: install beside GMCA, launch, verify separate settings, login, playback, subtitles, downloads and persistence. Done: real tester report for GoldHEN 14.02.
- [ ] BL-002 Updater isolation and prerelease behavior. Done: positive/negative channel tests and manual confirmation where possible.
- [ ] BL-003 Tagged release. Done: Cinema tag, matching version, PKG and checksums visible on Releases, no upstream release overwritten.
- [ ] BL-004 Desktop development harness. Done: actual build and screenshot pipeline, no mockups presented as real.

## P1 — Core unified architecture and Cinema shell

- [x] BL-005 Connection registry and capability-aware provider adapters; preserve native Jellyfin server login and Stremio account/add-on sync. Done (alpha.2): every configured server/account runs concurrently, each bound to its own credentials; Stremio keeps account login + add-on sync. Console check pending.
- [x] BL-006 Async aggregation, paging, cancellation, timeout and bounded metadata/artwork cache. Done (alpha.2): per-call 8 s deadline with partial results, bounded route/member/row caches, in-flight callbacks cancelled on rebuild. Paging of a *combined* section is a merged window (see BL-017).
- [x] BL-007 Unified catalog identity and conservative deduplication. Done (alpha.2): provider ids first (IMDB/TMDB/TVDB), identical title + year (±1) without ids, conflicting ids veto, episodes only on an exact (season, episode) slot.
- [ ] BL-008 Combined Home, Movies, Shows and universal search, optional source filters. Home/Continue Watching/search/All movies/All shows done (alpha.2); **source filters in the UI missing** (config keys exist). Two-server + Stremio acceptance must still be run on hardware.
- [x] BL-009 Combined Continue Watching and details with source chooser. Done (alpha.2): one CW row across sources, one row per title listing every source's files labelled by provider, playback/progress/subtitles routed to the owning source.
- [ ] BL-010 Persist Classic/Cinema switch, dark/light/OLED theme and accent; Classic unchanged.
- [ ] BL-011 Controller shell, hero, lazy horizontal rows, continuous vertical scroll and focus restoration. Done: controller-only navigation without dead ends, fallback art and no blocking requests.
- [ ] BL-012 Details/season/episode UI and Library/Sources management. Done: all inherited features reachable, provider-specific browse remains available.
- [ ] BL-013 Performance and UX acceptance: stress test large catalogs, measure memory/frame times and verify on PS4 where possible.

### Known gaps introduced by aggregation (alpha.2)

- [ ] BL-017 Combined-section pagination: each source is asked for `[0, start+size)` and the merged list is sliced, so `TotalRecordCount` is a sum of sources (an upper bound, dedupe can make it larger than reality) and very deep pages are capped at 300 rows per request.
- [ ] BL-018 Downloading a file that belongs to a NON-preferred source uses that source's `downloadUrl` but the preferred source's auth headers (`authHeaders()` is per-request). Needs a header-per-source call path before cross-source downloads are trustworthy.
- [ ] BL-019 Person pages, collections and playlists stay scoped to the preferred source (routed, never merged).
- [ ] BL-020 Settings UI for aggregation: `cinema_unified`, `cinema_source_order`, `cinema_disabled_sources` are config-only today.
- [ ] BL-021 Provider badge/section label localization: the combined sections are titled "All movies"/"All shows" in English for now.

## P2 — Live TV

- [ ] BL-014 Authorized M3U/M3U8 source management, multiple playlists and combined channels.
- [ ] BL-015 Groups, search, favorites, logos, EPG/XMLTV where supplied, reliable playback and channel error states.
- [ ] BL-016 Verify channel formats and player behavior on real PS4; do not claim unsupported formats.

## P2 — Kids & Family and access control

- [ ] BL-017 Family categories, approved sources and rating policy, restricted profile setup.
- [ ] BL-018 Adult PIN, profile switching, separate history/favorites, fail-closed rating handling.
- [ ] BL-019 Enforce access policy across all content entry points, including global search, history, details and direct playback. Done: documented negative/bypass tests and console verification before safety claims.

## Continuous release gates

- [ ] BL-020 Unit/integration tests for new pure logic and provider failures; regression coverage for Classic and playback.
- [ ] BL-021 Bound memory, virtualize rows, cancel offscreen requests, profile responsiveness and degrade gracefully.
- [ ] BL-022 Error, empty, offline and missing-art states; redact credentials and tokens.
- [ ] BL-023 Version, changelog, CI PKG, checksums, release validation and physical-console results recorded separately.

## Out of scope

Copying commercial assets or branding; distributing content or subscriptions; replacing working provider/playback systems without a documented need; modifying the preserved torrent-engine branch. Authorized IPTV and restricted local profiles are explicitly in scope.
