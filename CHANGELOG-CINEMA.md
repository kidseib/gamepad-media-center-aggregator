# GMCA Cinema — changelog

Cinema's history, newest first. GMCA's inherited history stays in [`CHANGELOG.md`](CHANGELOG.md)
and is not rewritten here.

Release tags are `cinema-vX.Y.Z`. The section whose heading matches the tag's version becomes the
GitHub release body (see `docs/RELEASING-CINEMA.md`).

## [2.0.0-alpha.2] - 2026-12-01

**Alpha 2 — one library instead of a provider switcher.** With more than one source configured,
Home, Movies, Shows, Continue Watching, search and every detail page now come from **all** of them
at once: one row per title, every source's files behind it, no active-provider switch needed.

### Unified library

- A new aggregating backend sits behind the same `media::Backend` interface the whole UI already
  used, so nothing in the interface had to be rewritten: `AppConfig::backend()` returns it whenever
  more than one source is configured and the unified library is on.
- Every configured source is opened simultaneously: each Jellyfin/Emby server, the Plex connection
  and every Stremio account. Each child backend is bound to its own connection for the duration of a
  call (`media::ScopedSource`); Stremio accounts are pinned to their own add-on list and auth key
  (`AddonEngine::bindSources`), so a non-active account never re-syncs or overwrites the stored
  collection of the active one.
- Combined `All movies` and `All shows` sections appear alongside each source's own libraries, so
  provider-specific browsing is still one tab away. Per-source section titles carry the source name.
- Combined Continue Watching merges every source's row into one, ordered by when each title was last
  watched, with the furthest saved position kept.
- Universal search queries every source at once and merges the answers, one row per title.

### Matching — conservative by design

- Identity comes from provider ids first (IMDB/TMDB/TVDB). Jellyfin/Emby now expose their
  `ProviderIds`, Plex its `Guid[]` array, Stremio its IMDB id.
- A title merges only when ids agree, or — without ids — when the normalized titles are identical
  and both years are known and within one. A conflicting id is a hard veto even for identical names.
  A movie never matches a series, and a title with no year and no ids is never merged.
- Episodes merge on an exact `(season, episode)` slot with the numbers present and positive, so
  seasons, specials (season 0) and unknown numbering never collapse into each other.
- Merging never overwrites: the preferred source keeps its artwork, summary and wording, and the
  others fill only what is missing and add their playback rows.

### Sources and playback

- Preferred source order: **Jellyfin → Emby → Plex → Stremio**, configurable. It decides which
  source owns a merged row and what automatic picks choose; Stremio is therefore a fallback for a
  title already in an owned library. Manual source selection keeps every row, labelled by provider.
- Playback, progress, subtitles, watched flags and personal lists are routed back to the source that
  owns the item (`agg:<source>:<native id>` ids), so playing a Stremio file of a merged title talks
  to Stremio, and a played Stremio source also saves its own progress.

### Reliability

- Every fan-out has its own deadline (8 s) and delivers partial results: an offline, slow or broken
  source contributes nothing and never blocks the other rows. Callbacks are cancelled when the
  backend is rebuilt.
- Artwork from every source is resolved against that source's server before merging, so a poster
  from a second Jellyfin server does not silently point at the first one's URL.
- Remembers at most 8192 playback routes, 1024 merged shows and 256 merged rows, to bound memory on
  the console.

### Settings (stored in the config file; no UI switch yet)

- `cinema_unified` (default `true`), `cinema_source_order` (default as above),
  `cinema_disabled_sources` (server ids). Turning `cinema_unified` off restores Alpha 1's
  single-active-source behaviour exactly.

### Verification for this release

- **L0 (real runs):** 43 standalone logic tests pass, including the new matching/merging/ordering
  tests (`tests/test_aggregate_match.cpp`, `tests/test_aggregate_merge.cpp`).
- **L1 (partial):** the aggregating backend, the Jellyfin, Plex and Stremio backends, the Stremio
  add-on engine and the merge/match headers were parsed with `g++ -fsyntax-only` against stubbed
  third-party headers. `config.cpp` could not be checked that way locally (it pulls mpv/SDL headers
  that are not installed here); the full PS4 compile is the real gate and is CI's job.
- **L2/L3:** not established by this commit. The PS4 package this section accompanies is built by
  the CI workflow; installing and using it on a GoldHEN 14.02 console is still required before any
  of the above is called console-verified.

## [2.0.0-alpha.1] - 2026-12-01

**Alpha 1 — the baseline that can be installed next to GMCA.** No interface redesign yet: this
release exists so every later Cinema build has a reproducible PS4 package, its own identity, its
own settings and its own update channel to sit on top of.

### Identity — Cinema is its own application

- The package is built as `GMCACinema` instead of `GMCA`. On the PS4 that gives Cinema its own
  `/data/GMCACinema` folder, so configuration, downloads, torrent state and watch history are
  **completely separate** from an installed GMCA. Nothing is migrated, read or overwritten.
- New PS4 title ID `GMCX00000` (GMCA uses `GMCA00000`) and content id for this title: the console
  installs Cinema beside GMCA, and neither package replaces the other.
- New update-helper title `GMCU00001`, so each product's self-update helper lives under its own
  `/system/vsh/app/` entry.
- Home-screen name is `GMCA Cinema`; the about screen, window title and Plex/Jellyfin client
  strings report Cinema's own name and version.
- Cinema's version line starts at **2.0.0**, independent of GMCA's 1.x, so the two version
  histories never interleave.

### Updates — upstream GMCA can never be installed over Cinema

- The updater now reads **`kidseib/gamepad-media-center-aggregator`** releases only (the branch
  previously pointed at the torrent line's fork, whose releases are GMCA-titled packages).
- The update channel is defined by the **`cinema-v*` tag**: only those releases are candidates.
  Upstream GMCA's `v*` tags are ignored by construction, not by luck.
- Releases are selected from the release **list**, not `/releases/latest` (which ignores
  prereleases and could resolve an upstream tag). A prerelease is offered only to a build that is
  itself a prerelease.
- The PS4 update helper already refuses a package whose title id is not the running app's. With
  the new title id, a GMCA `.pkg` handed to Cinema's helper is rejected rather than installed.
- The rule lives in `app/include/utils/release_channel.hpp` and is unit-tested
  (`tests/test_cinema_channel.cpp`), so it cannot drift from the docs.

### Packaging and CI

- New PS4-only workflow (`.github/workflows/cinema-ps4.yml`): builds the package in the pacbrew
  container with the same pinned dependencies as GMCA (including the SHA-256-pinned libtorrent
  packages), stages a human-readable `GMCA-Cinema-PS4-<version>.pkg`, writes `SHA256SUMS.txt`, and
  publishes a prerelease for `cinema-v*` tags — then verifies the release carries its assets.
- The workflow refuses to publish when the tag and `CMakeLists.txt` version disagree, and when
  the changelog lacks a matching section.

### Documentation

- `AGENTS.md` (identity, branches, rules), `ROADMAP.md`, `docs/BACKLOG.md`, `docs/TESTING.md`,
  `docs/RELEASING-CINEMA.md`, and this changelog.

### Verification for this build

- Logic tests run locally: `test_cinema_channel` passes.
- The PS4 package is produced by GitHub Actions from this tag. **It has not been installed or
  run on a physical PS4 as part of this release** — no console is attached to the build
  environment. Treat behaviour on hardware as unverified until a tester reports back.

### Known limitations

- The Cinema layout does not exist yet: this build shows the inherited GMCA interface.
- No Classic/Cinema switch, no new themes, no hero banners or carousels yet — Alpha 1 is
  deliberately the identity/plumbing baseline.

## [Unreleased]

- Product direction: unified multi-provider Home, Movies, Shows, global search and Continue Watching are core requirements; preserve Stremio account sync and multiple Jellyfin connections.
- Roadmap now includes authorized IPTV/Live TV and restricted Kids & Family profiles with access-control enforcement.
- Alpha 1 CI packaging and artifact upload verified; formal tagged release and physical PS4 testing remain pending.

- Cinema shell: Home / Movies / Shows / Search / Library / Sources / Settings.
- Settings ▸ Appearance ▸ Layout (Classic | Cinema), Dark / Light / OLED Black themes with
  customisable accent.
- Hero banner, artwork-driven backgrounds, horizontal carousels, landscape Continue Watching
  cards, redesigned details and season/episode browsing.
