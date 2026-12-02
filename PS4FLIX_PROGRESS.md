# PS4flix — development checkpoint

Standalone native C++17 media center for PS4 (Jellyfin, Plex, Emby and
community/open sources). No web rewrite, no DRM or commercial catalog
integrations, no companion PC. `torrent-engine` is untouched and release tags
are unchanged.

## Where we are

| | |
|---|---|
| Current code HEAD | `fa6d6d09d1c9ac1373f41218ebac6f99e64effd6` |
| Branches | `ps4flix-freebuff` and `cinema-development` share this work; both fast-forward from the checkpoint |
| Version | 2.2.4 development package |
| Latest package | `PS4flix-PS4-54` — 66,859,493 bytes, `PS4flix-PS4-2.2.4.pkg` SHA-256 `69c02ef5…c9a255` |
| Package ZIP | SHA-256 `0c3e679f…36d82c4` |
| Target | physical PS4 testing by the owner; **not console-verified by this work** |

The 2.2.3 CI failures named in the mission were already fixed before this
checkpoint. The current work closes **SRC-01** (unified sources) for 2.2.4 while
keeping the single-source and Classic paths intact.

## 2.2.4 — playback routing and unified sources

- **Source-qualified identities.** A merged row id names its source's stable
  `AppServer` id (`agg:s<escaped-source-id>:<native>`), never a list position.
  Reordering, disabling and re-enabling a source cannot retarget a saved link,
  watchlist row, offline item or queued download. Old `agg:<index>:<native>`
  ids decode through `cinema_source_id_baseline`, frozen from every configured
  source — including disabled or unusable ones — at first run of this format,
  never through today's order.
- **One live library.** `AppConfig::sourcesChanged` is the only configuration
  change signal. Home, MediaCollection, Search, movie/show/season details and
  DownloadManager subscribe. Disabling a source removes its rows from the
  library already on screen and reloads, without a restart or a focus jump.
- **Unavailable states are explicit.** An item from a switched-off source can
  no longer open, play or download: details show a plain notice, playback and
  download refuse to resolve the id, and no URL, token or artwork is produced.
  A download already in flight is cancelled only when its own source stopped
  resolving. Shows and seasons get the same source-aware treatment as movies.
- **Sources screen lifecycle.** One row per configured source with provider,
  name, library count, Connected/Error/Off status, active count, A + D-pad
  ordering, Y enable/disable, X retry only for a failed row, LB refresh all.
  The last usable source cannot be switched off, and Classic mode keeps its
  chosen source. The toggle no longer logs through a reference into a status
  vector that the board rebuild replaces (that was a real `bad_alloc` abort).
- **Accurate fan-out.** The diagnostics line and aggregate logs name only the
  sources the library is actually asking, so a switched-off server disappears
  even while its row remains visible as Off.
- **Persisted state.** `cinema_disabled_sources`, `cinema_source_servers`,
  `cinema_source_id_baseline` and `cinema_aggregate_ids` live in the existing
  settings JSON. Accounts, ids, playback and licensing behaviour are unchanged.

## Verification

- L0 whole suite: **49/49 files pass** (`g++ -std=gnu++17 -Wall -pthread`,
  entry-point tests, no local PS4 toolchain).
- `tests/test_aggregate_identity.cpp`: **53 checks** — source-keyed encode /
  decode, stable ids across reorder, old-format baseline decode, live disable
  through the real chooser, re-enable, and no fall-through to the source now at
  an old index.
- `tests/test_source_arrangement.cpp`: **16 checks** — disabled/unusable
  exclusion, pinned order, all-off, same-provider pins, late-added sources and a
  baseline that still retains disabled/unusable sources.
- `cinema-ps4` run **46817224337** on code HEAD `fa6d6d09` is green:
  `build-ps4` success, artifact `PS4flix-PS4-54`, 66,859,493 bytes, package
  SHA-256 `69c02ef5a3cf67390eda6b2b43435fa14fc251acbaf80213b64fa6eb57c9a255`.
  The `release` job is correctly skipped for a development checkpoint.
- `ui-capture` run **46817224338** on `fa6d6d09` is green on **attempt 3**
  (all five scenarios): the `sources` lifecycle job drives two local mock Jellyfin
  servers, presses Y, and captures `04-source-disabled.png` (Off row,
  `1 of 2 sources active`, footer naming only the active server); log evidence
  includes `config: unified library over 1 source(s)` and
  `sources: 'mock-server' disabled`. Artifact `PS4flix-desktop-sources-40`
  (334,311 bytes, ZIP SHA-256 `01346fd8…39b88d`). **Not console-verified**: the
  capture is the desktop GLFW build against mock servers, not a physical PS4.

## Known limits

- No physical PS4 or real remote Jellyfin/Plex/Emby server was exercised here;
  the desktop capture uses two local mock servers.
- The source lifecycle is proven by a captured desktop frame and log, not by a
  full merged-grid visual walkthrough; the identity and exclusion behaviour is
  covered by L0 tests.
- Sources screen strings are English-only.
- A pre-upgrade build's numeric id written after a reorder cannot be told apart
  historically; it decodes through the baseline frozen at first run of the
  source-keyed format.

## Next action

**SRC-02 / SRC-04 polish.** Add per-source library filters and the single-source
notice to the unified grid, then SRC-03 provider badges and explicit detail
attribution. Do not begin Stremio or profile work until those source-management
pieces are merged; no console claims without owner testing.

## Ground rules for the next session

- Branch from the latest `cinema-development`; never touch `torrent-engine`.
- Preserve existing ids, accounts, settings, Classic UI, licensing and tags.
- Run L0 plus targeted CI before each push; keep this file to current HEAD,
  evidence, blockers and the exact next action.
- Commit and push coherent tested increments, and verify the remote refs.
