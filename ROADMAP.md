# GMCA Cinema — roadmap

**Permanent objective:** a polished, standalone PS4 media center with one unified browsing experience for every enabled authorized media source. Cinema layout and unified aggregation are both core deliverables. Classic browsing remains available.

Status: **CI verified** means an actual build succeeded; **console verified** requires physical hardware results. Planned work is not a shipped feature.

## M1 — Independent Alpha 1 baseline (CI verified; hardware pending)

- [x] Separate title `GMCX00000`, updater `GMCU00001`, data `/data/GMCACinema`, version and update channel.
- [x] PS4 compile, package, checksum and artifact upload succeeded ([build 2](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46579202083)).
- [ ] Publish tagged Cinema release; verify its assets and updater prerelease behavior.
- [x] Tester report (GoldHEN PS4 14.02): Alpha 1 installed, launched, and Jellyfin + Stremio account login work.
- [ ] Still to confirm on hardware: coexistence with GMCA packages, playback, subtitles, downloads, settings persistence and updater isolation as a written checklist.
- [ ] Reproduce and fix any regressions before declaring a stable baseline.

## M2 — Appearance and controller-first Cinema shell (next)

- [ ] Persist Classic/Cinema layout, dark/light/OLED theme, user accent; preserve Classic.
- [ ] Home, Movies, Shows, Search, Library, Sources, Settings navigation; reserve Kids and Live TV until functional.
- [ ] Hero banner, horizontal poster carousels, continuous vertical category browsing, lazy loading, landscape Continue Watching cards.
- [ ] Rich details, season/episode browser, progress, playback and existing context actions; restore focus and scroll position.
- [ ] Controller-only setup and browsing, readable text and accessible focus indicators.

## M3 — Unified library and universal search (implemented; console verification pending)

Implemented in `2.0.0-alpha.2` (`api/aggregate/`), on top of the existing backend interface:

- [x] Independent provider connections: every configured Jellyfin/Emby server, the Plex connection and each Stremio account run concurrently, each bound to its own url/token/user (Stremio to its own add-on list and auth key).
- [x] Asynchronous fan-out with per-call deadline, partial results and cancellation; one offline source cannot block a row.
- [x] Combined Home rows, Continue Watching, search, and `All movies`/`All shows` sections, plus per-source sections kept intact.
- [x] Conservative deduplication: provider ids first, identical title + year (±1) without ids, conflicting ids veto, movies never match series.
- [x] Episodes merged on an exact (season, episode) slot; specials and unknown numbering never cross; every merged row lists each source's playback files, labelled by provider.
- [x] Source preference (Jellyfin → Emby → Plex → Stremio, configurable) drives row ownership and automatic picks; manual selection preserved.
- [ ] Provider filters in the UI (per-source toggles exist in the config, not in Settings yet).
- [ ] Acceptance on hardware: two Jellyfin libraries + Stremio catalogs visible together, one source offline, one search covering all of them — **not yet verified on a console**.
- [ ] Cinema shell (M2) still to come; the unified library is the release priority for Alpha 2.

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
