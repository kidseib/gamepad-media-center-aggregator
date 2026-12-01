# GMCA Cinema — roadmap

Status legend: **done** = in a release · **in progress** = being built now · **next** = queued ·
**later** = designed, not started.

## M1 — Identity, isolation, reproducible PS4 baseline · done (2.0.0-alpha.1)

Goal: a PS4 package that can be installed beside GMCA, with its own settings and its own update
channel, built reproducibly from a tag.

- [x] Separate app identity: `GMCACinema`, title `GMCX00000`, helper `GMCU00001`, `/data/GMCACinema`
- [x] Cinema version line (2.0.0) and content id, independent of GMCA's
- [x] Updater: fork repo + `cinema-v*` channel + title-id guard; upstream packages uninstallable over Cinema
- [x] PS4-only CI that builds, checksums and publishes the package, then verifies the assets
- [x] Docs: AGENTS, roadmap, backlog, testing, releasing, changelog
- [x] Logic test for the channel rules (runs without a console or a GPU)
- [ ] Console confirmation of the install beside GMCA (needs a tester with GoldHEN 14.02)

## M2 — Cinema configuration layer · next

Goal: everything the layout needs to be switchable and themed, with Classic untouched.

- [ ] `APP_LAYOUT` setting (Classic | Cinema), default Classic until Cinema is stable
- [ ] `APP_THEME` gains OLED Black; accent colour becomes user-selectable (persisted)
- [ ] Theme tokens for Cinema (hero scrim, card elevation, caption hierarchy) in `AppConfig`
- [ ] Settings ▸ Appearance group: Layout, Theme, Accent
- [ ] Layout switch rebuilds the shell from config (same ordering rule as `applyTheme`)

## M3 — Cinema shell and browsing · later

- [ ] Home: hero banner (backdrop + logo + gradient + Play/Info), lazy horizontal carousels,
      continuous vertical category scroll, per-row "see all"
- [ ] Movies / Shows: unified catalog with source filter chips, poster grid, focus enlargement
- [ ] Landscape Continue Watching cards with progress bars
- [ ] Details: backdrop→background gradient, metadata pills, season/episode browser with stills
- [ ] Search: full-screen, poster-grid results, recent chips
- [ ] Library: downloads/offline + watchlist/favorites/collections, capability-aware
- [ ] Sources: connection list with status, per-provider browse (each backend keeps its own
      capabilities), add/edit/remove
- [ ] Scroll position and focus restored on returning from details and playback

## M4 — Performance and resilience on PS4 · later

- [ ] Async artwork only; bounded LRU texture cache; cancel loads for rows scrolled away
- [ ] Lazy row construction near the viewport; no network or disk on the UI thread
- [ ] Animation budget 120–300 ms, two crossfade layers maximum, 60 FPS target with graceful
      degradation to static artwork when the frame budget is at risk
- [ ] Empty/offline/missing-artwork states for every surface
- [ ] Log hygiene audit: no token, password or full URL in any log

## M5 — Unified home (optional, after M3 is stable) · later

- [ ] Single home combining connected libraries, with per-source filters
- [ ] Deduplication across providers; Continue Watching merged by recency
- [ ] Individual provider browsing remains a first-class entry (no capability is flattened)

## Constraints that apply to every milestone

- Cinema is derived from GMCA: keep the Apache-2.0 licence, NOTICE and the GMCA/Switchfin
  attribution intact.
- Never remove a working GMCA feature to make a layout simpler.
- Stability and responsiveness outrank visual effects; a dropped frame is a bug, a crash is a
  release blocker.
- No claim of console verification without a console.
