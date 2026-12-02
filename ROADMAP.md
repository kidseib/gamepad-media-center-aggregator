# GMCA Cinema — roadmap

**Permanent objective:** a polished, standalone household entertainment hub for the PS4, with one
unified browsing experience over every enabled authorized source, original cinematic presentation,
household profiles with real parental control, and Live TV, YouTube and Twitch as first-class
sources — without removing any GMCA capability and without breaking product identity, data
isolation or the updater channel.

Status words are defined in `AGENTS.md` (logic-tested / syntax-checked / CI-built / packaged /
published / console-verified). This file records evidence, not intentions: a box is ticked only
when the evidence exists, and "planned" is never written in the past tense.

Numbering note: milestones were renumbered on 2026-12-01 to cover the permanent scope. Mapping
from the old numbering: old M2 (shell) → M3; old M3 (unified library, delivered) → recorded inside
M2; old M4 (Live TV) → M5; old M5 (Kids) → M4; old M6 (quality) → M8 (continuous).

## M1 — Cinema identity baseline (published; 2.2.3 hardware pending)

- [x] Separate title `GMCX00000`, updater `GMCU00001`, data `/data/GMCACinema`, own version line and
      update channel (`release_channel::isCinemaTag`), unit-tested.
- [x] PS4 package produced by CI from the branch.
- [x] Tester report (GoldHEN, firmware 14.02): Alpha 1 installed, launched, Jellyfin + Stremio login.
- [x] Tagged [cinema-v2.2.3](https://github.com/kidseib/gamepad-media-center-aggregator/releases/tag/cinema-v2.2.3) with a verified package and SHA-256 checksum.
- [ ] Coexistence with an installed GMCA, playback, subtitles, downloads, settings persistence and
      updater isolation, as a written hardware checklist.

## M2 — Stabilisation and the first published release (current)

Product-name note (2.2.0): the household-facing name is **PS4flix**; the package token
`GMCACinema`, title ID, data folder and updater are deliberately unchanged (see `AGENTS.md`).


Evidence: `cinema-ps4` run 46586001683, commit `3012f2d`, conclusion success — job `build-ps4`
built and uploaded the package, job `release` was **skipped** (branch push, not a tag).

- [x] Unified library over every configured source, conservative matching, combined episodes,
      universal search, routing by native id (Alpha 2).
- [x] Combined-section pagination reports an honest total and stops at the end of the merged list
      (`api/aggregate/window.hpp`, `tests/test_aggregate_window.cpp`).
- [x] Cross-source downloads use the owning source's credentials (`authHeadersFor`).
- [x] A combined Home row's "see all" is served from the merged rows instead of a server that never
      had that key (the endless-loading page).
- [x] The watchlist/favourites list is the union of every source, not the preferred server's.
- [x] The combined grid pages from a growing cached merge instead of re-fetching its prefix, and
      an unresolved `agg:all:*` section resolves its catalogs instead of querying a whole library
      (syntax-checked; **console verification pending** — hardware still hung on 2.1.0).
- [x] A fan-out timeout names the stage and the number of silent sources on screen.
- [x] Source management UI: server names, connection status, enable/disable, refresh, preference
      order, active-source count, per-source errors, plus a per-library source filter in the
      unified grid and a diagnostics line naming partial loads (2.2.4, logic-tested; not
      console-verified).
- [x] Provider badges on posters and explicit attribution on details (server, all known providers,
      playback options, quality, preferred source, actual playback provider, catalog-vs-playable).
      **2.2.4-beta.4:** the persisted, default-off poster badge names every contributing source
      (duplicate names expand by type/host/id); merged details name every catalog source and the
      selected version's playback source, using catalog-only wording because opening a detail
      resolves no playback. The "playback confirmed" branch is test-pinned only, not a runtime claim.
      45 pure checks plus the `badges-on`, `badges-off`, `filtered` and `badges-duplicate` desktop
      captures; no console verification.
- [ ] Category visibility/overflow at 720p and 1080p; focus always scrolls into view.
- [x] Playback is routed by **(file path, source)**, so two servers that share a relative layout
      cannot play each other's file, and an ambiguous path is reported instead of guessed
      (`api/aggregate/route_table.hpp`, `tests/test_playback_route.cpp`, 2.2.4, logic-tested;
      not console-verified).
- [x] A single failing library no longer empties Home: `getHomeHubs` keeps the rows that arrived
      and names the ones that did not (2.2.3, logic-tested fan-out + capture job `hang`).
- [x] Every loader's failure path logs stage, duration and error; the fan-out lifetime has an L0
      test (`tests/test_aggregate_fanout.cpp`).
- [ ] Progressive loading for Home with independent per-source deadlines and a visible diagnostics
      line; loading indicators terminate on success, failure, timeout and cancellation.
      (Termination and logging are done; the per-source progressive rows and the persistent panel
      are not.)
- [x] Publish `cinema-v2.2.3` with one package, checksum and hardware status.
- [ ] Console acceptance: two Jellyfin servers + Stremio catalogues at once, one source offline,
      one search covering all, every category reachable, no hang.

## M3 — Cinema shell

- [ ] Persist Classic/Cinema layout, dark/light/OLED theme, user accent; Classic unchanged.
- [ ] Home, Movies, Shows, Search, Library, Sources, Settings navigation; Kids and Live TV reserved
      until functional.
- [ ] Hero banner, horizontal poster carousels, continuous vertical browsing, lazy rows, landscape
      Continue Watching cards.
- [ ] Rich details, season/episode browser, progress, existing context actions; restore focus and
      scroll position.
- [ ] Controller-only setup and browsing at 720p and 1080p, readable text, visible focus.

## M4 — Profiles, Kids and parental control (before IPTV, by decision)

- [ ] Several local profiles: name, avatar; independent history, favourites, recommendations,
      Continue Watching, appearance, source permissions.
- [x] One `ProfilePolicy` choke point (`app/include/cinema/profile_policy.hpp`) consulted by Home,
      Continue Watching, the merged grid and search; 58 logic checks in
      `tests/test_profile_policy.cpp`. Details, playback resolution and watchlist are not wired yet.
- [x] Kids rating rules: MPAA/TV/FSK/numeric age mapping, approved libraries/sources, unknown
      rating fails closed (logic-tested). The profile model that sets these rules is still open.
- [ ] PIN on adult profiles and settings, stored hashed, never logged.
- [ ] Documented negative/bypass tests before any parental-control claim.

## M5 — Live TV and IPTV

- [ ] Several authorized M3U/M3U8 sources with validation; combined channel groups.
- [ ] Logos, favourites, search, EPG (XMLTV) as a bounded window, not a whole-guide load.
- [ ] Unavailable channels, missing EPG and malformed playlists degrade visibly.
- [ ] Live-only playlists are never classified as movie libraries.
- [ ] Born behind the M4 policy gate; formats limited to what the PS4 decoder supports.

## M6 — YouTube (native, licence-gated)

- [ ] Licence and approach recorded in `docs/PROVIDERS.md` first: native Apache-2.0 implementation
      of the requests, **not** GPL-3.0 Playtube code; no relicensing without approval.
- [ ] Search, channels, playlists and playback; subscriptions only with a lawful account path.
- [ ] Capability negotiation for H.264 (the PS4 decodes no VP9/AV1); visible degradation when no
      playable rendition exists.
- [ ] No UI affordance for a feature that does not work end to end.

## M7 — Twitch (feasibility-gated)

- [ ] Feasibility verdict recorded (Helix metadata, official playback-token HLS, mpv decode).
- [ ] Browse, search, followed channels, live playback, controller-friendly device-code sign-in.
- [ ] No ad circumvention; documented limits (no low-latency mode, chat out of scope unless asked).

## M8 — Performance, resilience and release quality (continuous)

- [ ] Bounded artwork/texture cache, lazy virtualized rows, cancellable requests, no blocking I/O on
      the UI thread.
- [ ] Measured frame times and memory on large catalogues, stated with the method.
- [ ] Empty/offline/error states, retry, independent failure recovery; credentials never logged.
      Partly exercised: an unreachable remembered server no longer segfaults the first frame
      (`getUser()` fix, commit `5ef5c50b`), but the offline shell itself still needs a tested path.
- [x] **Desktop capture in CI (2026-12-01).** `.github/workflows/ui-capture.yml` builds the real
      app for Linux, runs it under Xvfb + llvmpipe against a mock Jellyfin, verifies the frames are
      not blank and uploads them. Green runs: 46614408110 (Home, light), 46616960226 (Home, Movies,
      Shows in the dark theme). Frames committed under `docs/ui-capture/`. PS4 acceptance is still
      reported separately and is still outstanding.
- [ ] Tests for matching, pagination, policy enforcement and source isolation; real PS4 acceptance
      reported separately from desktop capture.
- [ ] Versioned PKGs, checksums, changelog, reproducible CI, verified release assets, honest
      hardware status.

## Non-negotiable constraints

- Apache-2.0, NOTICE and upstream attribution preserved; original interface assets only.
- No removal of working provider features, playback, subtitles, downloads, offline library or
  connection management.
- `torrent-engine` stays untouched; Cinema changes land only on `cinema-development`.
- Stability, responsiveness and data isolation outrank visual effects; a crash or an access-control
  bypass is a release blocker.
- Incremental work only: never restart or recreate a working system. Report exactly what was tested.
