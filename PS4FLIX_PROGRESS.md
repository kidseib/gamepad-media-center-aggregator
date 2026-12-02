# PS4flix — development checkpoint

Standalone native C++17 media center for PS4 (Jellyfin, Plex, Emby and
community/open sources). No web rewrite, no DRM or commercial catalog
integrations, no companion PC. `torrent-engine` is untouched and release tags
are unchanged.

## Where we are

| | |
|---|---|
| Current code/CI HEAD | `c5dd3a3f2c83a1d984c14ecebb324cfe7e83dfd0` |
| Evidence docs commit | `8c2625b9851a98f013c1eb55f7bc431c90a22cdd` (this file; final tip may be one metadata correction later) |
| Repository tip | [ps4flix-freebuff](https://github.com/kidseib/gamepad-media-center-aggregator/tree/ps4flix-freebuff) — this checkpoint's commit; `cinema-development` points at the same commit |
| Branches | `ps4flix-freebuff` and `cinema-development` share this work; both fast-forward from the checkpoint |
| Version | 2.2.4 development package |
| Package on code HEAD | `PS4flix-PS4-73` — 66,859,492-byte artifact, `PS4flix-PS4-2.2.4.pkg` 67,436,544 bytes, SHA-256 `e1f76a62…be30` |
| Package ZIP | 66,859,492 bytes, SHA-256 `e8f663f8…387d` |
| Target | physical PS4 testing by the owner; **not console-verified by this work** |

The 2.2.3 CI failures named in the mission were already fixed before this
checkpoint. The current work closes **SRC-01** (unified sources) for 2.2.4 while
keeping the single-source and Classic paths intact.

## 2.2.4 — playback routing and unified sources

- **Source-qualified identities.** A merged row id names its source's stable
  `AppServer` id (`agg:s<escaped-source-id>:<native>`), never a list position.
  Reordering, disabling and re-enabling a source cannot retarget a saved link,
  watchlist row, offline item or queued download. Old `agg:<index>:<native>`
  ids decode through `cinema_source_id_baseline`, frozen from the *browsable*
  source order of the old format at first run of this one — never through
  today's order. A disabled predecessor therefore cannot steal an old index;
  a source that was already off at freeze time has no slot and its old ids stay
  unavailable rather than being guessed onto another source.
- **One live library.** `AppConfig::sourcesChanged` is the only configuration
  change signal. Home, MediaCollection, SearchTab and the detailed SearchResult
  page, movie/show/season details and DownloadManager subscribe. Disabling a
  source removes its rows from the library already on screen and reloads,
  without a restart. SearchTab and both SearchResult lists clear before their
  new request; a stale reply is dropped by generation. A grid that held the
  controller remembers that before its skeleton is shown and gives focus back
  to the rebuilt first page, unless the user already moved to the sidebar.
- **Unavailable states are explicit.** An item from a switched-off source can
  no longer open, play or download: details show a plain notice, playback and
  download refuse to resolve the id, and no URL, token or artwork is produced.
  A download already in flight is cancelled only when its own source stopped
  resolving. Shows and seasons get the same source-aware treatment as movies.
- **Sources screen lifecycle.** One row per configured source with provider,
  name, library count, Connected/Error/Off status, an on-count (enabled and
  usable; a failed but switched-on row still counts), A + D-pad ordering,
  Y enable/disable, X retry only for a failed row, LB refresh all. An
  unchecked row says so instead of promising an X action; the disable guard
  counts only connected sources, so a configured but unreachable one cannot
  become the dead-only last source. A failed row is still switchable off while
  another connected source remains; `AppConfig` separately refuses to leave no
  configured usable source, and Classic mode keeps its chosen source. The
  toggle no longer logs through a reference into a status vector that the board
  rebuild replaces (that was a real `bad_alloc` abort).
- **Accurate fan-out and state.** One eligibility rule (`AppConfig::sourceUsable`)
  drives the backend, the Sources count and diagnostics; Classic mode names only
  its active server. A refused toggle no longer logs success, queued downloads
  fail as soon as their source disappears, and a hand-edited all-off
  configuration fails closed instead of browsing the legacy source.
- **Source-change epochs.** Show and season pages, like movie details, ignore a
  reply that started before a source was disabled: re-enabling a source cannot
  repaint the restored page with the old backend's data.
- **Startup identity is null-safe.** `AppConfig::init()` reads the baseline
  marker from settings that can still be JSON null on a fresh install; a
  dedicated helper and L0 test cover that path, so the first launch cannot
  throw before login. An all-off configuration fails closed in Classic mode too.
- **Persisted state.** `cinema_disabled_sources`, `cinema_source_servers`,
  `cinema_source_id_baseline` and `cinema_aggregate_ids` live in the existing
  settings JSON. Accounts, ids, playback and licensing behaviour are unchanged.

## Verification

- L0 whole suite: **53/53 files pass** (`g++ -std=gnu++17 -Wall -pthread`,
  entry-point tests, no local PS4 toolchain). Two files have runner-supplied
  build steps: the routing runtime test includes
  `app/src/api/aggregate/source_routing.cpp`, and the provider-boundary test
  compiles `app/src/api/jellyfin/backend.cpp` into a separate object. Both
  link with `-Wl,--unresolved-symbols=ignore-all` because the browser-only
  halves are not in those binaries; the provider object's `.init_array` is
  stripped for that link (the tested URL/auth methods use no globals from it).
  Every other file uses the standard one-command form. `test_source_baseline`
  adds 5 checks for null settings, empty settings and the one freezing marker.
- `tests/test_aggregate_identity.cpp`: **53 checks** — source-keyed encode /
  decode, stable ids across reorder, old-format baseline decode, live disable
  through the real chooser, re-enable, and no fall-through to the source now at
  an old index.
- `tests/test_source_arrangement.cpp`: **18 checks** — disabled/unusable
  exclusion, pinned order, all-off, same-provider pins, late-added sources, and
  the browsable baseline proving an old `agg:0` id follows the enabled source
  past a disabled display slot.
- `tests/test_source_disable_guard.cpp`: **16 checks** — the pure
  `source_guard::evaluate` predicate, excluding the row being acted on, for
  Connected / Probing / Unknown / Error with and without another enabled or
  connected source, plus the no-other-source refusal.
- `tests/test_aggregate_source_runtime.cpp`: **18 checks** — constructs the real
  `AggregatedBackend` with two injected mock backends and calls the production
  `resolvePlayback`, `downloadUrlFor` and `authHeadersFor`. An id whose source
  is disabled (absent from the children) refuses playback and yields an empty
  download URL and empty credentials; an enabled source resolves its URL and
  token; and a row from source A whose version path is recorded as source B
  selects B through the same `RouteTable::childFor` on all three paths. The
  mocks read only the scoped source binding, never a hard-coded URL or token.
- `tests/test_provider_source_runtime.cpp`: **29 checks** — the provider-boundary
  proof. Two real `jellyfin::JellyfinBackend` children sit behind
  `AggregatedBackend`; the enabled source's own `downloadUrl`, `authHeaders` and
  direct-play `resolvePlayback` return its bound base URL, `api_key` token and
  MediaBrowser header. A row whose id names an absent source refuses playback
  and yields an empty download URL/header, even though the configured real
  provider is available. A version path owned by the other source selects that
  source's real provider for all three paths. It does not open a socket: the
  provider's pure bound URL/header builders are the evidence, and no Play or
  Download was clicked.
  Exact commands:

  ```sh
  # Guard predicate
  g++ -std=gnu++17 -Wall -pthread -Iapp/include \
    tests/test_source_disable_guard.cpp -o /tmp/tg && /tmp/tg
  # Real routing (routing unit included by the test; L0 stubs avoid Borealis)
  g++ -std=gnu++17 -Wall -pthread -Itests/l0_stubs -Iapp/include \
    -Ilibrary/borealis/library/include/borealis/extern \
    tests/test_aggregate_source_runtime.cpp \
    -Wl,--unresolved-symbols=ignore-all -o /tmp/ta && /tmp/ta
  ```

  Full L0 is **53 files**; `./tests/run.sh` is the canonical form and applies
  both special build steps itself. The provider file requires
  `objcopy`/`llvm-objcopy`; on a host without either, the runner prints an
  explicit `SKIP` and fails that required file rather than reporting a pass.
- `cinema-ps4` run
  [46862293319](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46862293319)
  on code HEAD `c5dd3a3f` is green: `build-ps4` success, artifact
  `PS4flix-PS4-73` (66,859,492 bytes; package 67,436,544 bytes, SHA-256
  `e1f76a62e4d221ace7fa3ddb283c948a203e24f0ab4dcc6a4d46920c12d2be30`); the
  `release` job is correctly skipped for a development checkpoint.
- `ui-capture` run
  [46866135491](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46866135491)
  is green on **attempt 1** (all five scenarios) on that same code commit. It
  was dispatched manually because the test-only increment does not match the
  workflow's `app/**`/`resources/**` path filter. Its `sources` lifecycle job
  passed its frame and log assertions; artifact `PS4flix-desktop-sources-55`
  is 723,527 bytes, ZIP SHA-256
  `71658c378c41401bee125ba006ac0992b598d0e2aee02c5281a382bb3b41e5df`.
  **Not console-verified**: the capture is the desktop GLFW build against local
  mock servers, not a physical PS4. **Not visually inspected**: this checkpoint
  did not open the artifact-55 frames; only the job's assertions were read, so
  no new frame content is claimed here. Search/detail pages after a disable and
  a refused Play/Download remain code- and runtime-test evidence, not captured
  clicks.

## Known limits

- No physical PS4 or real remote Jellyfin/Plex/Emby server was exercised here;
  the desktop capture uses local mock servers, including one dead source. The
  CI package size has varied between runs with no packaging change (25,427,968
  bytes on an older artifact vs 67,436,544 on artifact 73); the SHA-256 in the
  artifact is the identity to verify, and CI built the package successfully.
  This checkpoint did not visually inspect the new artifact-55 frames; the
  `ui-capture` job's own assertions passed. No frame content from that artifact
  is claimed here.
- The source lifecycle is captured on Sources, Home and Movies. Search and
  movie/show/season detail after a disable are covered by their subscriptions,
  generation guards and unavailable notice in code, but are not visual captures.
- Playback and download refusal for a switched-off source is runtime-tested
  against the real `AggregatedBackend` with provider-free mocks
  (`tests/test_aggregate_source_runtime.cpp`, 18 checks) and at the real
  provider boundary with two `JellyfinBackend` children
  (`tests/test_provider_source_runtime.cpp`, 29 checks). The disabled-source
  assertions cover playback and the source-qualified
  `downloadUrlFor`/`authHeadersFor(path, child)` used by the download queue.
  The legacy one-argument `downloadUrl(path)`/`authHeadersFor(path)` helpers
  still fall back to the preferred source when no route is recorded; they are
  not a disabled-source gate and are not claimed as one here. The provider test
  exercises the real bound URL/header builders through the aggregate, but no
  TCP request reaches a Jellyfin server, so it is not a provider/HTTP exchange
  and not a live-server test. It is **not visually verified**: no captured
  Play/Download click on a disabled row, no inspection of the new capture
  frames, and no console run. The neutral unresolved-row copy and
  Search/detail pages after a disable likewise remain code/test evidence, not
  screenshots.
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
