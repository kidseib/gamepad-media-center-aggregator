# GMCA Cinema — roadmap

**Permanent objective:** a polished, standalone PS4 media center with one unified browsing experience for every enabled authorized media source. Cinema layout and unified aggregation are both core deliverables. Classic browsing remains available.

Status: **CI verified** means an actual build succeeded; **console verified** requires physical hardware results. Planned work is not a shipped feature.

## M1 — Independent Alpha 1 baseline (CI verified; hardware pending)

- [x] Separate title `GMCX00000`, updater `GMCU00001`, data `/data/GMCACinema`, version and update channel.
- [x] PS4 compile, package, checksum and artifact upload succeeded ([build 2](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46579202083)).
- [ ] Publish tagged Cinema release; verify its assets and updater prerelease behavior.
- [ ] Test on GoldHEN PS4 14.02: coexistence with GMCA, launch, login, playback, subtitles, downloads, settings persistence and updater isolation.
- [ ] Reproduce and fix any regressions before declaring a stable baseline.

## M2 — Appearance and controller-first Cinema shell (next)

- [ ] Persist Classic/Cinema layout, dark/light/OLED theme, user accent; preserve Classic.
- [ ] Home, Movies, Shows, Search, Library, Sources, Settings navigation; reserve Kids and Live TV until functional.
- [ ] Hero banner, horizontal poster carousels, continuous vertical category browsing, lazy loading, landscape Continue Watching cards.
- [ ] Rich details, season/episode browser, progress, playback and existing context actions; restore focus and scroll position.
- [ ] Controller-only setup and browsing, readable text and accessible focus indicators.

## M3 — Unified library and universal search (core, alongside M2)

- [ ] Model independent provider connections and their capabilities; multiple Jellyfin servers and Stremio account/add-on sync are mandatory.
- [ ] Build asynchronous, cancellable catalog queries across all enabled connections; support pagination, per-provider timeouts and partial results.
- [ ] Combined Home, Movies, Shows, Search and Continue Watching with optional provider filters; no active-provider switch required.
- [ ] Deduplicate only on reliable IDs or conservative verified mappings; preserve seasons, episodes, versions and provider-specific metadata.
- [ ] Single details screen listing all available authorized playback sources; keep provider choice, progress sync, resume and native playback behavior.
- [ ] Keep Plex, Emby, Jellyfin and Stremio provider-specific browse and management as first-class options.
- [ ] Acceptance: two connected Jellyfin libraries and Stremio catalogs appear concurrently; one unavailable source does not block the others; one search returns results from all available sources.

## M4 — Live TV and IPTV (planned)

- [ ] Add/edit authorized M3U/M3U8 sources with validation and multiple active playlists.
- [ ] Combined Live TV channel groups, logos, favorites, guide (XMLTV/EPG where supplied), search and playback; retain provider filters.
- [ ] Handle unavailable channels, missing EPG and malformed playlists gracefully. Do not classify ordinary live-only playlists as movie libraries.
- [ ] Verify PS4 stream compatibility and preserve all existing player controls.

## M5 — Kids & Family and restricted profiles (planned)

- [ ] Family browsing with dedicated movies, shows and channels; configurable approved libraries and age limits.
- [ ] Local restricted profiles, adult PIN, safe profile switching, isolated history/favorites and appropriate provider authorization.
- [ ] Fail closed on unknown or disallowed ratings and unapproved sources; enforce restrictions across search, details, recommendations, deep links and playback.
- [ ] No claim of parental-control protection until bypass tests and physical-console testing pass.

## M6 — Performance, resilience and release quality (continuous across M2–M5)

- [ ] Bounded artwork/texture cache, lazy virtualized rows, cancellable requests, no blocking network or disk I/O on UI thread.
- [ ] Smooth controller input, measured frame times, memory usage and graceful fallback for slow sources; target 60 FPS where practical, not at the cost of stability.
- [ ] Empty/offline/error/missing-art states; retry and independent failure recovery; never log credentials or tokens.
- [ ] Unit tests for matching, pagination, profile enforcement and source isolation; integration tests, desktop UI capture and real PS4 acceptance testing.
- [ ] Versioned PKGs, checksums, changelog, reproducible CI, release asset verification and honest hardware status.

## Non-negotiable constraints

- Preserve Apache-2.0, NOTICE and upstream attribution; original interface assets only.
- No removal of working provider features, playback, subtitles, downloads, offline libraries or connection management.
- Keep `torrent-engine` untouched; land Cinema changes only on `cinema-development`.
- Stability, responsiveness and data isolation outrank visual effects. A crash or access-control bypass is a release blocker.
- Work incrementally; do not restart or recreate already-working systems. Report exactly what was tested.
