# PS4flix — development checkpoint

Standalone native C++17 media center for PS4 (Jellyfin, Plex, Emby and
community/open sources). No web rewrite, no DRM or commercial catalog
integrations, no companion PC. `torrent-engine` is untouched and the existing
release tag is unchanged.

## Where we are

| | |
|---|---|
| Current code HEAD | `b4bf61f7` — SRC-02/03/04 increment |
| Repository tip | `ps4flix-freebuff` and `cinema-development` share this work |
| Version | 2.2.4, published as the **`cinema-v2.2.4-beta.1` testing prerelease** |
| Release assets | one `PS4flix-PS4-2.2.4.pkg` + `SHA256SUMS.txt`, built by CI from the tag |
| Target | physical PS4 testing by the owner; **not console-verified by this work** |

This checkpoint publishes the validated 2.2.4 development line as a clearly
marked prerelease and closes the remaining source-management UI gaps from
SRC-01: per-source filtering of the unified grid, an honest partial-load line,
and provider attribution on details. SRC-01 itself is not reopened.

## 2.2.4-beta.1 — testing release

- **Per-source unified grid (SRC-02).** `media::GridQuery::sourceId` scopes a
  combined All movies / All shows grid to one configured source by its stable
  `AppServer` id. The aggregate resolves the id against its children, keeps only
  that child's libraries of the requested kind and pages that source alone — so
  the filtered page has that source's own order and total, not a hidden subset
  of the merge. The scope is part of the grid cache key
  (`aggregate::gridCacheKey`), so switching filters cannot serve the previous
  unfiltered merge. The Y filter dialog on a combined grid now carries a
  **Source** selector (All sources + each configured server); the choice is
  stored per library in the existing `LIBRARY_SORT` JSON and falls back to All
  sources when the saved source was disabled or removed.
- **No silent partial library (SRC-04).** `AggregatedBackend::gridReport`
  records which asked sources replied and which failed for the loaded window.
  `aggregate::gridCoverageNote` combines that with configured-but-inactive
  sources and produces one diagnostics line, e.g.
  `Only Jellyfin · NAS is contributing: Dead Server did not answer` or
  `2 of 3 sources are contributing: Living Room is switched off`. Several
  missing sources collapse to a count; a deliberate switch-off is worded apart
  from a failure; a complete load, a filtered grid and a single-source install
  say nothing. The line is posted as a sticky `ui::LoadStatus` warning after the
  first page, so the neutral "N items" result cannot hide it.
- **Detail attribution (SRC-03, partial).** A merged movie/episode detail lists
  `Available on Jellyfin · NAS, Plex · Home` under the genres and appends
  `· will play from <provider>` for the version selected in the existing version
  picker. Version labels already carried the server name. Poster badges (off by
  default) and catalog-vs-confirmed-playable wording remain open.
- **Carried from 2.2.4.** Playback, downloads and their credentials are routed by
  `(path, source)`; Settings ▸ Sources has per-source status, enable/disable,
  retry, refresh and controller ordering; source-keyed `agg:s<source>:<native>`
  ids decode old numeric ids through a frozen baseline; disabled sources are
  excluded from browsing, playback and downloads without a restart.

## Verification

- L0 whole suite: **54/54 files pass** (`./tests/run.sh`, exit 0), including the
  new `tests/test_grid_source_filter.cpp` (**32 checks**) for stable source-id
  selection, the filter inside the cache key, and the notice wording.
- The changed UI/aggregate sources pass a standalone syntax check against the
  in-tree Borealis headers. `media_movie.cpp` needs the CI toolchain's mpv and
  lunasvg headers, so its full compile is the PS4 CI job, not a local check.
- `cinema-ps4` builds one package from `cinema-v2.2.4-beta.1` and attaches it
  with `SHA256SUMS.txt`; the release job verifies the tag against
  `CMakeLists.txt` and exactly one `.pkg`. Run/artifact data is recorded below
  once the tag run finishes.
- `ui-capture` runs the five desktop scenarios against local mock servers; it is
  dispatched for this commit because the UI files changed. A green capture is
  desktop GLFW/llvmpipe evidence, not a PS4 result.
- Earlier on the 2.2.4 line: `cinema-ps4` run 46862293319 on `c5dd3a3f` built
  artifact `PS4flix-PS4-73` (package SHA-256
  `e1f76a62e4d221ace7fa3ddb283c948a203e24f0ab4dcc6a4d46920c12d2be30`), and
  `ui-capture` run 46866135491 passed all five scenarios on attempt 1.

## Known limits

- **No physical PS4** ran this build. No console verification, no install, no
  controller session on hardware.
- The new grid picker, diagnostics line and detail attribution were **not
  visually inspected**. The desktop capture job exercises the app and its mock
  servers, but a green job is not a reviewed frame; no frame content from this
  commit is claimed here.
- The notice and picker strings are English-only, like the Sources screen.
- The notice covers a combined grid. A source that fails during the section
  listing is reported by the existing `Library` fan-out diagnostics, not by the
  grid notice. The notice is not shown in Classic mode (single source).
- The provider attribution line is display-only; playback selection remains the
  real `(path, source)` route. It is hidden for single-source titles.
- No live Jellyfin/Plex/Emby server was exercised; the provider-boundary test
  uses real URL/header builders with no socket. Desktop captures use local mocks.

## Next action

**SRC-03 finish + Cinema milestone.** Add the optional poster provider badge
(off by default) and catalog-vs-confirmed-playable wording, then move to the
visible Cinema shell (hero, carousels, Continue Watching cards, focus/scroll
restoration) using captured desktop frames. Do not start Stremio or profile work
before that; no console claims without owner testing.

## Ground rules for the next session

- Branch from the latest `cinema-development`; never touch `torrent-engine`.
- Preserve existing ids, accounts, settings, Classic UI, licensing and tags.
- Run L0 plus targeted CI before each push; keep this file to current HEAD,
  evidence, blockers and the exact next action.
- Commit and push coherent tested increments, and verify the remote refs.
