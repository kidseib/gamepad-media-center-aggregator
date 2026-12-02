# PS4flix — development checkpoint

Standalone native C++17 media center for PS4 (Jellyfin, Plex, Emby and
community/open sources). No web rewrite, no DRM or commercial catalog
integrations, no companion PC. `torrent-engine` is untouched and release tags
are unchanged.

## Where we are

| | |
|---|---|
| Current code/CI HEAD | `60dfb7871b0c0797599cd1d0d6d786ecd5b1e11b` |
| Repository tip | [ps4flix-freebuff](https://github.com/kidseib/gamepad-media-center-aggregator/tree/ps4flix-freebuff) — this checkpoint's commit; `cinema-development` points at the same commit |
| Branches | `ps4flix-freebuff` and `cinema-development` share this work; both fast-forward from the checkpoint |
| Version | 2.2.4 development package |
| Package on code HEAD | `PS4flix-PS4-70` — 66,859,497-byte artifact, `PS4flix-PS4-2.2.4.pkg` 67,436,544 bytes, SHA-256 `50655a6b…244b` |
| Package ZIP | 66,859,497 bytes, SHA-256 `69d6cdca…5f8d` |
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

- L0 whole suite: **52/52 files pass** (`g++ -std=gnu++17 -Wall -pthread`,
  entry-point tests, no local PS4 toolchain). The routing runtime test is the
  one file that also compiles `app/src/api/aggregate/source_routing.cpp` and
  links with `-Wl,--unresolved-symbols=ignore-all` because the browser-only
  half of the class is not in that binary; every other file uses the standard
  one-command form. `test_source_baseline` adds 5 checks for null settings,
  empty settings and the one freezing marker.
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

  Full L0 (52 files). `tests/run.sh` now applies those routing-test flags
  itself and passes the whole suite; the explicit loop below is the equivalent
  manual form:

  ```sh
  for f in tests/test_*.cpp; do
    case "$f" in
      tests/test_aggregate_source_runtime.cpp)
        g++ -std=gnu++17 -Wall -pthread -Itests/l0_stubs -Iapp/include \
          -Ilibrary/borealis/library/include/borealis/extern "$f" \
          -Wl,--unresolved-symbols=ignore-all -o /tmp/ta && /tmp/ta ;;
      *)
        g++ -std=gnu++17 -Wall -pthread -Iapp/include \
          -Ilibrary/borealis/library/include/borealis/extern "$f" \
          -o /tmp/tt && /tmp/tt ;;
    esac || exit 1
  done
  ```
- `cinema-ps4` run
  [46855296928](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46855296928)
  on code HEAD `60dfb787` is green: `build-ps4` success, artifact
  `PS4flix-PS4-70` (66,859,497 bytes; package 67,436,544 bytes, SHA-256
  `50655a6bd4cfab67aa33de839aeef622a6f8b37f8da53a0a1a6340362b7b244b`); the
  `release` job is correctly skipped for a development checkpoint.
- `ui-capture` run
  [46855296922](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46855296922)
  is green on **attempt 1** (all five scenarios). The `sources` lifecycle job
  drives three local Jellyfin configurations — Mock :8096, Dead :8098 and
  Second :8097 — presses Y, and captures the complete lifecycle:
  - `03-sources.png`: three resolved rows, `3 of 3 sources on`, Mock focused;
    no row has an X action except the Error row.
  - `04-source-disabled.png`: Mock Disabled/Off, `2 of 3 sources on`, footer
    `Dead Server + Second Server` (the dead source is switched on but in
    Error).
  - `05-source-error.png`: Dead Server focused, `Error`, `X to retry` and the
    footer action `X Retry`.
  - `06-source-healthy.png`: Second Server focused, `Connected`, and **no**
    Retry action in the footer.
  - `06b-last-connected-guard.png`: Y on Second Server is refused because the
    only other on source is the dead one; the notice says to keep one
    connected source on. Log:
    `sources: 'second-server' is the last connected source; keep it`.
  - `06c-dead-disabled.png`: Y removes the failed Dead Server while Second
    stays connected, `1 of 3 sources on`, proving a failed row is not locked
    out by the guard. `sources: 'dead-server' disabled` in the log.
  - `06d-dead-reenabled.png`: Y switches Dead back on for the later Home/Movies
    checks; `sources: 'dead-server' enabled`, `2 of 3 sources on`.
  - `07-home-after-disable.png`: Home reopened with focus visible on the first
    card and footer `Dead Server + Second Server`; `home: 3 hub row(s) in 33 ms
    (sources: Dead Server + Second Server)` in the log.
  - `08-movies-after-disable.png`: Movies grid with focus visible on the Movies
    sidebar item and footer `Dead Server + Second Server`; the log reports
    `aggregate: grid rendered 8 row(s) ... (Dead Server + Second Server)` and
    `config: unified library over 2 source(s)`.

  Artifact `PS4flix-desktop-sources-52` (724,404 bytes, ZIP SHA-256
  `a250777c7b995da01f2c6da27228d4da37992f93fc2ffe203ea390593df1c4cc`). **Not console-verified**: the capture is the desktop
  GLFW build against local mock servers, not a physical PS4. **Not visually
  exercised**: Search and detail pages after the disable, and a refused
  playback/download, are code- and runtime-test-verified below, not captured.
  The neutral unresolved-row copy is code-level too: every captured Sources
  shot was taken after the three rows had resolved.

## Known limits

- No physical PS4 or real remote Jellyfin/Plex/Emby server was exercised here;
  the desktop capture uses local mock servers, including one dead source. The
  CI package size has varied between runs with no packaging change (25,427,968
  bytes on artifact 64 vs 67,436,544 on artifacts 60–62, 67 and 70); the SHA-256 in
  the artifact is the identity to verify, and CI built the package successfully.
  This checkpoint did not visually inspect the new artifact-52 frames; the
  `ui-capture` job's own assertions passed. Earlier artifact-49 frames were
  reviewed and are what the bullet descriptions above record.
- The source lifecycle is captured on Sources, Home and Movies. Search and
  movie/show/season detail after a disable are covered by their subscriptions,
  generation guards and unavailable notice in code, but are not visual captures.
- Playback and download refusal for a switched-off source is now runtime-
  tested against the real `AggregatedBackend` (`tests/test_aggregate_source_runtime.cpp`,
  18 checks), not only code-reviewed. Its children are injected provider-free
  mock backends, not listening provider/HTTP servers: it proves the routing
  gate and credential selection, not a Jellyfin/Plex exchange. It is **not
  visually verified**: no
  captured Play/Download click on a disabled row, and no console run. The
  neutral unresolved-row copy and Search/detail pages after a disable likewise
  remain code/test evidence, not screenshots.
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
