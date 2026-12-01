# GMCA Cinema — prioritised backlog

Ordered by what unblocks the most work first. Each item states its done-condition, so "done"
is not a matter of opinion.

## P0 — must happen before any UI milestone ships

1. **Console install test of Alpha 1.** Install `GMCA-Cinema-PS4-*.pkg` on a GoldHEN 14.02 PS4 with
   GMCA already installed; confirm both tiles exist, Cinema launches, Cinema writes only under
   `/data/GMCACinema`, GMCA's settings are untouched, and Cinema's title/version show correctly.
   *Done:* a report (pass/fail per line) from a tester. Nothing else can substitute for it.
2. **Updater negative test.** Point Cinema at a GMCA `.pkg` (or a release with a `v*` tag) and
   confirm no dialog offers it and no install is attempted. *Done:* code path reviewed + a unit
   test of the selection rule (already covered by `test_cinema_channel`) and a manual check on
   console when possible.
3. **Desktop build sanity.** Configure and build `PLATFORM_DESKTOP=ON` on a Linux/macOS box to
   catch compile errors before a CI round-trip. *Done:* build completes; recorded in the PR/commit.

## P1 — Cinema configuration layer (M2)

4. `APP_LAYOUT` item + persistence + Settings row. *Done:* value survives a relaunch; Classic
   renders exactly as before.
5. OLED Black variant + accent selection. *Done:* both outputs applied to the dark and light
   borealis themes; contrast checked on the settings screen and one content screen.
6. Cinema theme tokens (hero scrim, elevation, caption colours) declared once, used by Cinema
   views only. *Done:* no literal colour in Cinema view code.
7. Layout switch rebuild path. *Done:* switching Classic→Cinema→Classic twice in a session leaves
   no stale views, no leaked images and the same focus as a cold start.

## P2 — Cinema shell (M3)

8. Shell scaffolding: sidebar/top bar, hint bar, content host. *Done:* controller-only navigation
   reaches every tab; no dead ends.
9. Hero banner. *Done:* renders with backdrop+logo, falls back to poster, then to a typographic
   card; never blocks first paint on the network.
10. Poster carousel with focus enlargement. *Done:* scrolling stays smooth with 200+ items, images
    load asynchronously, off-screen rows release their textures.
11. Continue Watching landscape cards. *Done:* progress bar reflects server resume position;
    tapping resumes; back restores the same row and item.
12. Details redesign + season/episode browser. *Done:* Play/Resume, watched state, download,
    and every existing context-menu action still reachable.
13. Search, Library, Sources. *Done:* each provider's own capabilities are still honoured
    (e.g. no Watchlist row on a backend without one).

## P3 — Performance and polish (M4)

14. Bounded LRU texture cache with an explicit budget and metrics behind a debug flag.
15. Lazy row construction + image request cancellation for rows scrolled out.
16. Frame-time budget: measure on desktop with a synthetic 300-item catalog; document numbers.
17. Empty/offline/missing-artwork states for every Cinema surface.
18. Log redaction audit (`utils/log_redact.hpp`) across new code.

## P4 — Optional unified home (M5)

19. Aggregate home across connected servers with source filters, opt-in.
20. Deduplication and merged Continue Watching.
21. Per-provider browse entry preserved.

## Deferred / explicitly out of scope for now

- Copying Netflix/Apple TV/Stremio assets, logos or exact layouts (inspiration only).
- New media providers, new playback engines, new account systems.
- Refactoring `media::Backend` or the torrent engine; they work and are out of the blast radius.
