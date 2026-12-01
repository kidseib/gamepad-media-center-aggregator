# GMCA Cinema — prioritized backlog

Work in small verified increments. The goal is a complete unified media center; a green build alone is not a finished product.

## P0 — Baseline and delivery

- [x] Build and upload Alpha 1 PS4 PKG in CI ([successful run](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46579202083)).
- [ ] BL-001 Physical PS4 baseline: install beside GMCA, launch, verify separate settings, login, playback, subtitles, downloads and persistence. Done: real tester report for GoldHEN 14.02.
- [ ] BL-002 Updater isolation and prerelease behavior. Done: positive/negative channel tests and manual confirmation where possible.
- [ ] BL-003 Tagged release. Done: Cinema tag, matching version, PKG and checksums visible on Releases, no upstream release overwritten.
- [ ] BL-004 Desktop development harness. Done: actual build and screenshot pipeline, no mockups presented as real.

## P1 — Core unified architecture and Cinema shell

- [ ] BL-005 Connection registry and capability-aware provider adapters; preserve native Jellyfin server login and Stremio account/add-on sync. Done: independent simultaneous connections, no forced source switch.
- [ ] BL-006 Async aggregation, paging, cancellation, timeout and bounded metadata/artwork cache. Done: slow/offline provider cannot block first paint or other results.
- [ ] BL-007 Unified catalog identity and conservative deduplication. Done: matching IDs merge while distinct titles, episodes and versions stay correct.
- [ ] BL-008 Combined Home, Movies, Shows and universal search, optional source filters. Done: two Jellyfin servers and Stremio visible together, search covers all available sources.
- [ ] BL-009 Combined Continue Watching and details with source chooser. Done: provider-aware resume, next episode, playback, watch state and existing actions preserved.
- [ ] BL-010 Persist Classic/Cinema switch, dark/light/OLED theme and accent; Classic unchanged.
- [ ] BL-011 Controller shell, hero, lazy horizontal rows, continuous vertical scroll and focus restoration. Done: controller-only navigation without dead ends, fallback art and no blocking requests.
- [ ] BL-012 Details/season/episode UI and Library/Sources management. Done: all inherited features reachable, provider-specific browse remains available.
- [ ] BL-013 Performance and UX acceptance: stress test large catalogs, measure memory/frame times and verify on PS4 where possible.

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
