# GMCA Cinema — changelog

Cinema's history, newest first. GMCA's inherited history stays in [`CHANGELOG.md`](CHANGELOG.md)
and is not rewritten here.

Release tags are `cinema-vX.Y.Z`. The section whose heading matches the tag's version becomes the
GitHub release body (see `docs/RELEASING-CINEMA.md`).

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
