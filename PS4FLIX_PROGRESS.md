# PS4flix — development checkpoint

Standalone native C++17 media center for PS4 (Jellyfin, Plex, Emby and
community/open sources). No web rewrite, no DRM or commercial catalog
integrations, no companion PC. `torrent-engine` is untouched and the existing
release tag is unchanged.

## Where we are

| | |
|---|---|
| Current code HEAD | `794aede3` — SRC-02/03/04 increment + deadline notice fix |
| Repository tip | `ps4flix-freebuff` and `cinema-development` share this work |
| Version | 2.2.4, published as the **`cinema-v2.2.4-beta.1` testing prerelease** |
| Release assets | one `PS4flix-PS4-2.2.4.pkg` (67,436,544 B, SHA-256 `8cd56c01…`) + `SHA256SUMS.txt` |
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
  new `tests/test_grid_source_filter.cpp` (**72 checks**) for stable source-id
  selection, the filter inside the cache key, per-kind task selection and the
  notice wording. The same file pins per-source (not per-library) coverage (a
  server with two movie libraries is one contributing source) and a saved scope
  surviving a live Sources rebuild while the new backend resolves its catalogs.
- The changed UI/aggregate sources pass a standalone syntax check against the
  in-tree Borealis headers. `media_movie.cpp` needs the CI toolchain's mpv and
  lunasvg headers, so its full compile is the PS4 CI job, not a local check.
- `cinema-ps4` tag run **46920243769** (build-ps4 and release jobs) succeeded at
  `794aede3` and published the **prerelease**
  `cinema-v2.2.4-beta.1` with exactly two assets, `PS4flix-PS4-2.2.4.pkg` and
  `SHA256SUMS.txt`, from artifact `PS4flix-PS4-80`. The downloaded package is
  67,436,544 bytes, its computed SHA-256 is
  `8cd56c01fc2cbae0baa4b7b70111a61a443d109d463dbcdb3946a7cf3171cccd`, and
  `sha256sum -c SHA256SUMS.txt` plus GitHub's own asset digest both agree.
  Branch run **46920230198** also succeeded on the same commit.
- `ui-capture` run **46920230185** passed all five desktop scenarios (happy,
  slow, unavailable, hang, sources) on `794aede3`. The sources frames show the
  real diagnostics line under the unfiltered merged grid:
  `Movies · Only Second Server is contributing: Mock Jellyfin is switched off`,
  while the single-source happy Movies frame shows no notice. The Sources
  screen renders three rows with Connected/Error state and its controller
  hints. A green capture is desktop GLFW/llvmpipe evidence, not a PS4 result.
- Earlier on the 2.2.4 line: `cinema-ps4` run 46862293319 on `c5dd3a3f` built
  artifact `PS4flix-PS4-73` (package SHA-256
  `e1f76a62e4d221ace7fa3ddb283c948a203e24f0ab4dcc6a4d46920c12d2be30`), and
  `ui-capture` run 46866135491 passed all five scenarios on attempt 1.

## Known limits

- **No physical PS4** ran this build. No console verification, no install, no
  controller session on hardware.
- The diagnostics line was visually inspected in the sources capture frame
  described above. The **Source picker dialog and the movie detail
  attribution line were not captured**; the pure selection and coverage helpers
  are exercised by L0, but the dialog itself and the real backend filter branch
  are compiled rather than driven end-to-end.
- The notice and picker strings are English-only, like the Sources screen.
- The notice covers a combined grid. A source whose catalog listing fails is
  now counted in the notice as "did not answer"; the `Library` fan-out's own
  "all N/N answered" log line still counts an error callback as answered, so
  the notice/log pair is the honest one. The notice is not shown in Classic mode
  (single source).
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
