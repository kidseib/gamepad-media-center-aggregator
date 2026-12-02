# GMCA Cinema — prioritized backlog

Work in small verified increments. A green build is not a finished product, and a ticked item
carries its evidence (test, run id, release, or the tester report that proved it).

## Identifier scheme (fixed 2026-12-01)

The old list reused BL-017…BL-023 for two different areas. BL-001…BL-013 are referenced by past
changelog sections and stay as they are; everything after that is area-prefixed:

| Prefix | Area | Former IDs |
|---|---|---|
| `AGG-` | unified library, aggregation gaps | BL-017…BL-021 (aggregation section) |
| `LIV-` | Live TV / IPTV | BL-014…BL-016 |
| `FAM-` | Kids & Family, access control | BL-017…BL-019 (family section) |
| `QUA-` | release gates and quality | BL-020…BL-023 |
| `CIN-` | Cinema interface | — |
| `SRC-` | source management and attribution | — |
| `PRF-` | profiles and PIN | — |
| `YTB-` | YouTube | — |
| `TWT-` | Twitch | — |

## P0 — Delivery hygiene and the current release

- [x] BL-001 Build and upload the PS4 package in CI (run 46579202083).
- [x] BL-004 Desktop harness exists (`scripts/ui-audit/`), macOS-only as written.
- [x] BL-004b **Linux harness and screenshot CI** (`scripts/ui-audit/run_desktop.py`,
      `mock_jellyfin.py`, `ui-capture.yml`). Green runs 46614408110 and 46616960226; frames in
      `docs/ui-capture/2026-12-01-run-46616960226/`. Real desktop frames, not console frames.
- [ ] BL-004c Mock poster payloads decode to nothing, so every capture shows the app's placeholder
      tiles. Serve valid PNG/JPEG bytes from `mock_jellyfin.py` and re-capture to verify artwork,
      aspect ratios and the fade masks visually.
- [ ] BL-004d Exercise slow and unavailable sources in the capture job. **Partly done (2.2.3):** the
      `hang` job now runs two sources (one stalling `/Items`, one answering) and asserts partial
      rows + the stalled source named + the grid rendered + the app alive; `unavailable` covers a
      refused source. Still missing: a job where *no* source answers (the error state), and the
      slow-source job asserting the 3 s request budget rather than a watchdog.
- [x] QUA-01 Publish the first tagged release, `cinema-v2.2.3` (run 46770482632).
- [ ] QUA-02 Linux-runnable L0 runner (compile each `tests/test_*.cpp` directly; `run.sh` passes
      `-arch x86_64` and only works on macOS).
- [ ] QUA-03 XML attribute lint: every `brls:` attribute used in `resources/xml/**` must exist on the
      class being inflated, or the inflate aborts at runtime.
- [ ] BL-002 Updater isolation and prerelease behaviour on hardware.
- [x] BL-003 Downloaded and verified the 2.2.3 release assets and embedded branding.

## P1 — Stabilisation of the unified library (current milestone)

- [x] AGG-01 Combined-section pagination reports an honest total and terminates
      (`aggregate/window.hpp`, `tests/test_aggregate_window.cpp`). Deep pages still cap at 300 rows;
      exact paging of a merged window remains approximate by nature.
- [x] AGG-02 Cross-source downloads use the owning source's credentials
      (`Backend::authHeadersFor`, overridden by the aggregator).
- [x] AGG-04 Combined Home rows keep their merged rows, so "see all" no longer asks one server for
      a key it never had (`rememberHub`/`serveMergedHub`).
- [x] AGG-06 Watchlist/favourites are the union of every source, not the preferred server's.
- [x] AGG-08 A single failing library no longer empties Home: `JellyfinBackend::getHomeHubs`
      tolerates per-request failure, keeps the rows that arrived and names the ones that did not
      (2.2.3, syntax-checked; capture job `hang` asserts it).
- [x] AGG-09 The fan-out completion counter is a tested unit
      (`app/include/api/aggregate/fanout.hpp`, `tests/test_aggregate_fanout.cpp`, 29 checks):
      one `done` per load, strong reference held by the deadline, one completion per slot.
- [x] AGG-10 Failed sources are counted and named instead of dropped: Continue Watching, combined
      grids and the grid cache all report `F failed` (2.2.3).
- [ ] AGG-03 Person pages, collections and playlists stay scoped to one source (routed, never
      merged) — documented, not merged by design.
- [ ] AGG-05 Localise "All movies"/"All shows" and the source labels (14 languages in parity).
- [ ] AGG-07 Settings UI for aggregation: `cinema_unified`, `cinema_source_order`,
      `cinema_disabled_sources`; also closes the missing per-source filters (BL-008).

## P1 — Source management and attribution

- [x] SRC-01 Sources screen: one row per configured source with its name, type, connection status,
      enable/disable, refresh, and its own error text; plus the active-source count. **2.2.4:**
      Settings → Sources (`view/sources_manager`, `api/source_status`), persisted in
      `cinema_disabled_sources` / `cinema_source_servers`, controller reorder A + D-pad, Y on/off,
      X retry only on an error row, LB check all. Live `sourcesChanged` reload, explicit unavailable
      states in movie/show/season details and downloads, last-source guard, source-keyed ids with a
      browsable legacy baseline, source epochs on details, one eligibility rule, and queued-download
      revalidation. `tests/test_source_arrangement.cpp` (18 checks), source-keyed identity
      `tests/test_aggregate_identity.cpp` (53 checks), null-safe baseline marker (5 checks), pure
      disable guard (16 checks) and real routing runtime test (18 checks). L0 52/52. Green on CI
      HEAD `60dfb787`: `cinema-ps4` 46855296928 (artifact `PS4flix-PS4-70`,
      66,859,497 bytes; package 67,436,544 bytes, SHA-256
      `50655a6bd4cfab67aa33de839aeef622a6f8b37f8da53a0a1a6340362b7b244b`) and `ui-capture`
      46855296922 (attempt 1, all five scenarios), whose
      `sources` job captures the enabled, disabled and error states: `03-sources.png` shows three
      rows and `3 of 3 sources on`; `04-source-disabled.png` shows Mock Off and `2 of 3 sources on`
      with the footer naming only `Dead Server + Second Server`; `05-source-error.png` has
      `X Retry` on the Error row and `06-source-healthy.png` has none; Y on the last connected row
      is refused in `06b-last-connected-guard.png`, while `06c-dead-disabled.png` and
      `06d-dead-reenabled.png` show the failed row is still switchable. Sources artifact
      `PS4flix-desktop-sources-52` (724,404 bytes, ZIP SHA-256
      `a250777c7b995da01f2c6da27228d4da37992f93fc2ffe203ea390593df1c4cc`). Not
      console-verified; capture uses local mock servers including one dead source; screen strings
      English-only. The Play/Download refusal itself is runtime-tested against the real
      `AggregatedBackend`, not captured.
- [ ] SRC-02 Preferred order editor (Jellyfin → Emby → Plex → Stremio by default), applied without a
      restart surprise: the backend rebuilds and the UI says so. **Partly done (2.2.4):** moving a
      row in Sources rewrites the order at once and that order is the routing preference;
      source-keyed `agg:` ids mean a reorder cannot retarget a saved download/watchlist/offline row.
      Remaining: the per-source filter polish (AGG-07).
- [ ] SRC-03 Optional poster provider badge (off by default) and explicit detail attribution:
      server, every known provider, playback options, quality, preferred source, the provider that
      will actually play, and catalog availability distinguished from confirmed playable.
      The multi-version selector now includes server names alongside quality in the development build.
      **Playback selection is source-qualified (2.2.4, logic-tested):** routes are keyed by
      (file path, source), the clicked row's source wins, downloads and cross-source credentials
      follow the same rule, and an ambiguous path is reported instead of using the server that
      happened to be recorded last (`api/aggregate/route_table.hpp`, 36 checks). The order editor
      and poster badges remain open; the Sources screen is done (SRC-01).
- [ ] SRC-04 Never fall back silently: when only one source is contributing, the UI says so and
      names the reason (disabled, error, timeout).

## P1 — Cinema interface

- [ ] CIN-01 Category bar: visible, scrolling, never clipped or off-screen at 720p and 1080p.
- [ ] CIN-02 Focused item always scrolls fully into view (rows, grids, tab bar).
- [ ] CIN-03 Home / Movies / Shows / Search always reachable with a controller, no dead ends.
- [ ] CIN-04 Progressive Home: rows appear as sources answer; each source has its own deadline.
- [ ] CIN-05 Loading states terminate on success, failure, timeout and cancellation; a slow source
      never leaves a spinner running. **Partly done:** every loader terminates, and failure paths
      now log stage + duration (`home: failed after …`, `MediaCollection <id>: page N failed …`);
      the persistent multi-provider diagnostics panel is still open (SRC-01).
- [ ] CIN-06 Error states that say what failed and offer retry; on-screen diagnostics (bounded log
      view, credentials redacted).
- [ ] CIN-07 Persisted Classic/Cinema layout, dark/light/OLED theme, accent; Classic unchanged.
- [ ] CIN-08 Hero, carousels, continuous vertical browsing, landscape Continue Watching cards.
- [ ] CIN-09 Rich details, season/episode browser, focus and scroll restoration.

## P2 — Profiles, Kids and parental control (before Live TV, by decision)

- [ ] PRF-01 Profile model: name, avatar, independent history, favourites, recommendations, Continue
      Watching, appearance and source permissions; stored per profile.
- [x] PRF-02 One `ProfilePolicy` choke point (`app/include/cinema/profile_policy.hpp`), consulted by
      Home, Continue Watching, the merged grid and search (2.2.3, logic-tested — 58 checks). Still
      open: details, playback resolution, watchlist and the per-source child routes must consult it
      too, and the policy has to be installed from a real profile.
- [ ] PRF-03 PIN for adult profiles and settings, hashed, never logged; profile switching.
- [x] PRF-04 Kids profile rules: age limits from MPAA/TV/FSK/numeric ratings, approved
      libraries/sources, unknown rating fails closed (2.2.3, logic-tested). Still open: the profile
      model and storage (PRF-01), per-profile history separation, and the UI that sets the policy.
- [ ] PRF-05 Documented bypass tests (search, details, deep link, history, direct playback) before any
      parental-control claim.

## P2 — Live TV and IPTV

- [ ] LIV-01 Several authorized M3U/M3U8 sources with validation and multiple active playlists.
- [ ] LIV-02 Combined groups, logos, favourites, search, EPG/XMLTV where supplied, bounded window.
- [ ] LIV-03 Graceful unavailable channels, missing EPG, malformed playlists; live-only playlists are
      never movie libraries; formats limited to H.264/HEVC on PS4.

## P2 — YouTube (native, licence-gated)

- [ ] YTB-01 Record the licence decision in `docs/PROVIDERS.md`: native Apache-2.0 request layer; the
      GPL-3.0 Playtube tree is not copied and Cinema is not relicensed without approval.
- [ ] YTB-02 Search, channels, playlists, playback.
- [ ] YTB-03 Subscriptions only through a lawful account path that actually works on a controller.
- [ ] YTB-04 H.264 rendition negotiation and visible degradation when none exists (no VP9/AV1 decode
      on PS4).

## P3 — Twitch (feasibility-gated)

- [ ] TWT-01 Feasibility verdict recorded: Helix metadata + official playback-token HLS + mpv decode.
- [ ] TWT-02 Browse, search, followed channels, live playback, device-code sign-in.
- [ ] TWT-03 Documented limits; no ad circumvention.

## Continuous release gates

- [ ] QUA-04 Tests for matching, pagination, policy enforcement and source isolation; provider
      failure coverage; Classic and playback regressions.
- [ ] QUA-05 Bound memory, virtualize rows, cancel offscreen requests, degrade gracefully; measured
      numbers, not adjectives.
- [ ] QUA-06 Version, changelog, CI package, checksums, release validation, and physical-console
      results recorded separately from automated ones.

## Out of scope

Copying commercial assets or branding; distributing content or subscriptions; relabelling
third-party work as ours; modifying the preserved `torrent-engine` branch; any feature not on the
approved permanent-goal list.
