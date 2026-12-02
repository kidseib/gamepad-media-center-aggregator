# GMCA Cinema — changelog

Cinema's history, newest first. GMCA's inherited history stays in [`CHANGELOG.md`](CHANGELOG.md)
and is not rewritten here.

Release tags are `cinema-vX.Y.Z`. The section whose heading matches the tag's version becomes the
GitHub release body (see `docs/RELEASING-CINEMA.md`).

The `2.0.0-alpha.1` and `2.0.0-alpha.2` sections record CI-built package artifacts.
The first tagged release is [cinema-v2.2.3](https://github.com/kidseib/gamepad-media-center-aggregator/releases/tag/cinema-v2.2.3).

## [2.2.4-beta.4] - 2026-12-02 (testing prerelease)

Fourth testing build of 2.2.4; closes the SRC-03 poster-provenance gap and finishes the SRC milestone.
It is a CI-built prerelease for hardware testing, not a stable release, and it has not run on a
physical PS4.

### Posters can name their sources, if you ask

Settings now has **Provider badges on posters**, off by default and saved with the rest of the
configuration. When it is on, a movie or show that the unified library merged from two or more
configured sources carries a small badge at the foot of its poster (`Mock Jellyfin + Second Server`).
The card reads the setting once per cell; with it off, no badge is laid out or measured and the grid
keeps its previous layout. The provenance travels with the merged row, not with a display name: two
servers both called `Jellyfin` expand to one label per source (stacked, so a narrow poster cannot
hide the second host) and add the stable source id when two accounts share a host.
The same disambiguation names the selected source in the filter picker, the
persistent stage line and the diagnostics line, so two same-named servers never
collapse to one ambiguous label there either.

Merged provenance is also kept separately from the 256-row detail cache. Browsing
past that cache and opening an earlier merged title still shows every catalog
source and the selected playback source instead of silently dropping the line.

### The detail line says what is known, not what is hoped

A merged movie or episode detail now reads
`Catalog lists Mock Jellyfin, Second Server  ·  Selected playback source: Second Server`. The first
half is catalog metadata; the second names the version picker's source without calling the route
playable or confirmed. The **Playback confirmed from …** wording is implemented and test-pinned
for a real resolve, but the detail screen itself resolves no playback, so this build honestly
uses only the catalog-known state. Single-source titles keep the line hidden, and legacy path-only
routing is untouched.

### A filtered grid names its source on screen

The combined Movies/Shows stage line (also used by the load status) now includes the active source
after a Y-dialog filter, e.g. `Movies · Mock Jellyfin (jellyfin · 127.0.0.1:8097)`, so the scope is
visible without reopening the dialog and two same-named servers stay distinct. When the saved
source is removed or the scope falls back to all sources, the suffix disappears with it; the
previous source name cannot remain on screen.

### Verification for this build

- `cinema-ps4` run **46953889732** (build 95) passed L0 and the PS4 build on `7318b42c`;
  `ui-capture` run **46953889617** passed all nine scenarios.
- Release run **46959618228** published `cinema-v2.2.4-beta.4` with exactly one
  `PS4flix-PS4-2.2.4.pkg` (67,567,616 bytes) and `SHA256SUMS.txt`; SHA-256
  `dd772955c34df9b51814b4835ed8253ea2fecd0bb7234dc15980cf57c55864bc`, verified
  with `sha256sum -c` and against GitHub's asset digest.
- L0: **55/55 files pass** on Linux. `tests/test_source_badges.cpp` adds 45 checks for duplicate
  labels, stable-id ordering, catalog-only/confirmed wording and the unattributed legacy case;
  `tests/test_grid_source_filter.cpp` grows to 80 checks, including the no-stale-label rule.
- `ui-capture` adds `badges-on`, `badges-off`, `filtered` and `badges-duplicate` beside the five
  existing scenarios. Each asserts the app log: the exact badge label, the catalog-only detail line,
  the absence of a `Playback confirmed` claim, no badge with the setting off,
  `grid status label: Movies · Mock Jellyfin (jellyfin · 127.0.0.1:8097)` for the scoped grid, and both host suffixes when two
  servers share a display name. The duplicate frame also exposed a wrapped attribution line pushing
  the synopsis under the status bar; the detail spacing now keeps it clear. Non-blank frame checks
  still run too.
- `cinema-ps4` runs L0 before building the package.
- **No physical console ran this build.** The package is CI-built from this tag with
  `SHA256SUMS.txt` next to it.

## [2.2.4-beta.3] - 2026-12-02 (testing prerelease)

Third testing build of 2.2.4; closes two source-scope defects found in the final review of beta.2.
It is a CI-built prerelease for hardware testing, not a stable release, and it has not run on a
physical PS4.

### The saved scope is judged per source

Beta.2 kept a saved scope while "the catalog" was unresolved, but one source answering first made
that flag true and cleared a scope whose own source was still loading: page 0 could be unfiltered
while page 1 became filtered. Catalog resolution is now checked for the saved source itself
(`AggregatedBackend::catalogResolved(id)`), so another source's answer cannot clear it; once its
catalog is known, a source without the requested kind still falls back to all sources.

### A filtered grid says when its source died

A deliberately scoped grid had no partial-load notice, so a selected source that failed produced an
empty `All movies` page that looked like an empty library. A scoped page now reports
`Jellyfin · NAS did not answer` (or `The selected source did not answer`), while a source that
answered with zero rows stays a valid empty library. The grid also retries unfiltered if the backend
rejects the saved scope because the source has no library of that kind.

### Verification for this build

- L0: **54/54 files pass** on Linux; `tests/test_grid_source_filter.cpp` has **77 checks**, including
  per-source scope resolution and the filtered-failure note.
- `cinema-ps4` runs L0 before building the package; `ui-capture` still runs all five desktop scenarios.
- **No physical console ran this build.** The package is CI-built from this tag with
  `SHA256SUMS.txt` next to it.

## [2.2.4-beta.2] - 2026-12-02 (testing prerelease)

Second testing build of 2.2.4. It fixes what the beta.1 desktop sources capture exposed in the
merged library. This is a prerelease for hardware testing, not a stable channel release, and it has
not been installed or run on a physical PS4.

### A failed catalog is named, not omitted

A configured source whose catalog request (`/Views`) fails or times out has no libraries in the
merge, so beta.1 dropped it from the diagnostics line entirely: the line named only a source the
user had deliberately switched off. Catalog failures and timeouts are now recorded per source and
counted in the same notice as `did not answer`. The sources capture that revealed this now runs an
assertion that both the switched-off and the dead source are named.

### Coverage counts sources, not libraries

A server with two movie libraries contributed two tasks to one grid window, so a two-server install
could read `2 of 3 sources are contributing` and a complete library could look partial. Task
statuses are now folded per source: duplicate libraries count once, a source counts as contributing
when any of its libraries answered, and a catalog failure is counted once even though it has no
task. The picker also offers only sources that actually carry the current kind, so a show-only
server can no longer be saved as a Movies scope that always errors.

### A saved scope survives a live Sources change

Switching a source off or reordering one rebuilds the aggregate. The rebuilt backend has no
catalogs yet, and beta.1 cleared the saved per-library scope at that moment, fetching page 0
unfiltered and potentially page 1 filtered under a different cache key. An active saved source is
now kept while the new backend resolves its catalogs; once they are known, a source that does not
carry the kind falls back to all sources and the grid retries unfiltered instead of keeping an
error page. The one-shot catalog resolver also clears its guard after a failed retry.

### Verification for this build

- L0: **54/54 files pass** on Linux (`./tests/run.sh`); `tests/test_grid_source_filter.cpp` has
  **77 checks**, including per-source folding, catalog-failure reporting, per-kind picker options
  and scope preservation across a rebuild.
- The `cinema-ps4` workflow now runs the L0 suite before `build-ps4`, and the release job depends on
  that build, so a package cannot be published from a commit whose logic tests fail.
- `ui-capture` runs the five desktop scenarios against local mock servers; the sources scenario
  asserts the exact notice text for the switched-off and dead sources. A green capture is desktop
  GLFW/llvmpipe evidence, not a PS4 result.
- **No physical console ran this build.** The package is produced by GitHub Actions from this tag
  with `SHA256SUMS.txt` next to it.

## [2.2.4-beta.1] - 2026-12-02 (testing prerelease)

First testing build of 2.2.4: one PS4 package and `SHA256SUMS.txt`, built by CI from this tag.
This is a prerelease for hardware testing, not a stable channel release. **It has not been
installed or run on a physical PS4** — the package is CI-built and logic-tested only.

### Choose one source inside the unified library (SRC-02)

**Settings ▸ Sources** already ordered and switched sources on or off. Now the unified **All
movies** / **All shows** grid has a **Source** selector in its Y filter dialog: *All sources* or one
configured server. The choice is stored per library and applied in the backend, not by hiding
merged rows afterwards — a title on two servers is still shown once, under the chosen server's
ownership, with that server's playable version. A source that was disabled or removed while the
filter was saved falls back to *All sources* instead of leaving an empty grid.

### A merged library says when it is not whole (SRC-04)

The diagnostics line under the grid now names a partial load instead of letting it look complete:
`Only Jellyfin · NAS is contributing: Dead Server did not answer` or
`2 of 3 sources are contributing: Living Room is switched off`. A deliberate switch-off is worded
differently from a failure, several missing sources are collapsed into a count, and a single-source
install or a complete load says nothing. The filter itself is exempt: choosing one source is not a
partial load.

### Details attribute the source (SRC-03)

A title carried by more than one server shows `Available on Jellyfin · NAS, Plex · Home` under its
genres, plus `will play from …` for the version selected in the existing version picker. The
per-version labels keep the server name, and playback/download routing still follows
`(path, source)`, so the line and the actual file cannot disagree for a normal merged row.

### Also in 2.2.4

- Playback, downloads and their credentials are keyed by **(path, source)**; two servers with the
  same relative layout can no longer play or download each other's file.
- **Settings ▸ Sources**: per-source status, enable/disable, retry, refresh, controller ordering,
  last-source guard, live reload and explicit unavailable states for disabled sources.
- Source-keyed `agg:s<source>:<native>` ids, with old numeric ids decoded through a frozen baseline.

### Verification for this build

- L0: **54/54 files pass** on Linux (`./tests/run.sh`); the new
  `tests/test_grid_source_filter.cpp` has 32 checks for stable source selection, filter-aware grid
  cache keys and the notice wording.
- The package is produced by GitHub Actions from this tag, with `SHA256SUMS.txt` next to it. The
  release workflow verifies the tag matches `CMakeLists.txt` and that exactly one `.pkg` is attached.
- **No physical console ran this build.** Desktop captures use the local mock servers, not a PS4.
  The grid filter, notice and attribution line were not visually captured at this checkpoint.

## [2.2.4] - unreleased (`ps4flix-freebuff`)

### Filter a merged library by source, and say when it is partial (SRC-02/SRC-04)

The unified **All movies** / **All shows** grid gains a per-library **Source** selector (Y). It is
applied by the aggregate backend (`GridQuery::sourceId`) before paging, so a filtered page is that
source's own order and total rather than a hidden subset of the merge; the filter is part of the
grid cache key, and a saved source that no longer exists falls back to all sources. An unfiltered
grid now reports a one-source page on the diagnostics line, naming whether the other sources failed,
were switched off or missed the fan-out deadline (`api/aggregate/grid.hpp`,
`api/aggregate/aggregated_backend.cpp`, `tests/test_grid_source_filter.cpp`, 77 checks). A source
whose catalog (`/Views`) request fails is named too, and coverage counts distinct sources: one
server with two movie libraries is one source, never a phantom "2 of 3".
Movie details list the servers carrying the title and the provider the selected version will use.

### Playback follows the source the row came from, not the file path alone

A merged row's files were routed for playback by the **path alone** (`routes[partKey]`). Two
authorized servers that keep the same layout — the same NAS mount, a mirrored drive, a re-import —
serve the same relative path (`/media/Movies/Arrival.mkv` on both), so the second row merged
overwrote the first and clicking a film could ask the other server for a path only it does not
serve: a 401/404 on play, or another server's file.

Routes are now keyed by **(path, source)**: `api/aggregate/route_table.hpp`. The clicked row's
source wins even when another source has that path; a path only one source serves still routes
without a hint; an ambiguous path never resolves to a different server (the row's own source is
kept and the collision is logged); and re-recording the same (path, source) refreshes the item id
instead of duplicating the source. An id with no source of its own (an offline-cache entry, a saved
link) plays from the first source that actually serves the path, rather than assuming the preferred
one has the file.

Downloads are source-qualified too: the queue asks the backend which source the row came from
(`sourceOf`) and fetches that part with `downloadUrlFor(partKey, child)`, including that server's
credentials. A part with no source of its own uses the only source that serves the path when there
is one, and the preferred source (logged) when the path is ambiguous — never the server whose
registration happened to be recorded last.
`tests/test_playback_route.cpp` holds the collision rules (36 checks).

Playback, downloads and their credentials now select a (path, source) pair through the same
`RouteTable::childFor` policy: the row's source wins when it serves the path, a version served only
by another configured source goes there, and an ambiguous path falls back to the row's source. A
stale row source can no longer play a part that only another source owns while its download goes
to that owner.

CI-built on `c5dd3a3f`: `cinema-ps4` run
[46862293319](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46862293319)
succeeded and uploaded artifact `PS4flix-PS4-73` (66,859,492 bytes; package 67,436,544 bytes,
SHA-256 `e1f76a62e4d221ace7fa3ddb283c948a203e24f0ab4dcc6a4d46920c12d2be30`); `ui-capture` run
[46866135491](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46866135491)
passed all five desktop scenarios on attempt 1 (dispatched manually because this test-only
increment does not match the workflow's path filter). Not console-verified; the route rules are
logic-tested (`tests/test_playback_route.cpp`, 36 checks). The refusal path for a switched-off
source is now runtime-tested at two levels: provider-free children
(`tests/test_aggregate_source_runtime.cpp`, 18 checks) and the real `JellyfinBackend` behind the
aggregate (`tests/test_provider_source_runtime.cpp`, 29 checks): a disabled-only id throws before
resolving, `downloadUrlFor` and `authHeadersFor` return empty, an enabled source returns its own
signed URL and MediaBrowser credentials, and a version path owned by another source selects that
source through the same `RouteTable::childFor` on playback, download and credentials. The disabled
assertions are scoped to playback and the source-qualified `downloadUrlFor`/`authHeadersFor(path,
child)` used by the queue; the legacy one-argument helpers still fall back to the preferred source
when no route is recorded and are not claimed as a disabled-source gate. The real provider test
uses its bound URL/header builders; it opens no HTTP connection, is not a live server exchange,
and is not a captured Play/Download click or console verification.

### Sources are managed inside the app (SRC-01)

Settings now opens a **Sources** screen (Settings → Sources) that a controller can use end to end.
Every configured source has its own row: provider badge, display name, live connection state
(connected / error / disabled / checking), served library count, and the failure reason in plain
language ("Not signed in", "Server unreachable", a timeout, the provider's own message). The state
comes from a real probe of that source's own `/library/sections` through a bound temporary
backend — not a placeholder, and not the aggregate's mixed answer.

- **A** grabs a row and the D-pad moves it; the saved order (`cinema_source_servers`) is what
  `arrangeSources` displays and `chooseSources` uses for browsing and playback/download fallback, so
  the top usable source really is the preferred one. **Y** switches a source on or off
  (`cinema_disabled_sources`), **X** exists only on a row in error and retries that source, **LB**
  re-checks every source. Focus is visible on the row, the screen opens on the first enabled and
  usable source in routing order (not necessarily the one currently connected), and B returns to
  Settings.
- A disabled source is dropped from `buildUnifiedSources` entirely: no merged row, no URL, no
  credentials, and the backend is rebuilt when the setting changes. The screen refuses to switch
  off the last **connected** source: a configured but unreachable source no longer satisfies the
  guard, so the library cannot be left with a dead-only fallback. It explains why instead of
  leaving an empty library, while a failed row remains switchable off as long as another
  connected source is on; a refused Classic-mode toggle is reported instead of logged as success;
  and a hand-edited all-off configuration fails closed (a backend that cannot browse or produce a
  URL) rather than silently using the source the household switched off.
- Re-probing keeps each still-enabled row's last answer until its new probe replaces it, so
  toggling one source no longer flashes the other healthy rows back to "Not checked"; a newly
  re-enabled row starts at Checking, and a disabled row is shown as Off without being probed.
- Both settings live in the same settings JSON as the rest of the app (`setting["cinema_disabled_sources"]`,
  `setting["cinema_source_servers"]`, `setting["cinema_source_id_baseline"]`); ids, accounts and
  existing settings are untouched.
- **Rows are identified by source, not position.** A merged row's id names the source's stable
  `AppServer` id (`agg:s<source>:<native>`), so reordering the list no longer changes what an
  offline-cache entry, a saved link, a watchlist row or a queued download means. Old numeric ids
  (`agg:<index>:…`) still decode, through the BROWSABLE source order frozen in
  `cinema_source_id_baseline` when this format first ran — never through today's order. The old
  format indexed only browsable sources, so a disabled predecessor must not take the first slot.
  A source already off at freeze time was not in that list; its old ids stay unavailable instead
  of being guessed onto another source.
- **The library reloads at once.** `AppConfig` owns one `sourcesChanged` signal, fired on
  enable/disable, reorder and server removal; Home, library grids, SearchTab and the detailed
  SearchResult page subscribe and reload, so a switched-off source's rows leave the merged library
  the user is already looking at, without reopening the tab or restarting. SearchTab and both
  SearchResult lists clear before the new request, and a reply that started before the change is
  dropped by its generation. An item from a now-disabled source that is opened, played or
  downloaded afterwards gets a plain "switched off" answer — its id resolves to nothing, never to
  the source that now occupies the old slot — and no download URL or credentials are produced for it.
- Focus is kept where the user is: a probe answering for another source does not snap the list back
  to the first row, one eligibility rule (`AppConfig::sourceUsable`) drives the backend, Sources
  count and diagnostics, and only a failed row carries the **Retry** action, with the failure reason
  on the row; a healthy row has no check action, an unresolved row says "Not checked yet" instead
  of promising an X action it does not register, and **LB** refreshes every source.
- Show and season pages carry a source epoch: a reply that started before a disable is ignored after
  the page is restored, so it cannot repaint the new source's page with the old backend's data.
  Queued downloads fail at once when their source disappears, not only when another transfer wakes
  the queue.

`tests/test_source_arrangement.cpp` (18 checks) covers disabled/unusable exclusion, the pinned
order, the all-off case, same-provider pins, late-added sources, and the browsable baseline proving
an old `agg:0` id follows the enabled source past a disabled display slot;
`tests/test_aggregate_identity.cpp` (53 checks) covers source-keyed encode/decode, an id surviving a
reorder, live disable through the real chooser, re-enable, old-format decode through the frozen
baseline, and exclusion of a switched-off source without falling through to the source now at its
old index. `tests/test_source_baseline.cpp` (5 checks) pins the null-safe baseline marker used from
`AppConfig::init()` on a fresh install. `tests/test_source_disable_guard.cpp` (16 checks) drives
the pure `source_guard::evaluate` predicate for Connected / Probing / Unknown / Error, with and
without another enabled or connected source, and the no-other-source refusal; the row being acted
on is excluded. The whole L0 suite is 54/54 (Linux; the provider-boundary file needs
ELF `objcopy`/`llvm-objcopy`, and the runner fails rather than silently skipping it).

CI-built on `c5dd3a3f`: `cinema-ps4` run
[46862293319](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46862293319)
succeeded and uploaded artifact `PS4flix-PS4-73` (66,859,492 bytes; package 67,436,544 bytes,
SHA-256 `e1f76a62e4d221ace7fa3ddb283c948a203e24f0ab4dcc6a4d46920c12d2be30`); `ui-capture` run
[46866135491](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46866135491)
is green on all five scenarios on **attempt 1**. Its `sources` job uploaded
`PS4flix-desktop-sources-55` (723,527 bytes, ZIP SHA-256
`71658c378c41401bee125ba006ac0992b598d0e2aee02c5281a382bb3b41e5df`).
**Not console-verified**: the capture uses local mock servers, including one dead source, not a
physical PS4. **Not visually verified**: this checkpoint did not inspect the artifact-55 frames;
only the job's assertions were read, so no new frame content is claimed. Search and detail pages
after a disable, a refused Play/Download, and the neutral unresolved-row copy remain code-path
and runtime-test evidence, not captures. The screen's strings are English-only. A baseline written by an earlier 2.2.4
development build is replaced once by the corrected browsable computation; no release tag ever
shipped that pre-release key, and later runs keep the frozen result. Old numeric ids decode through
the baseline frozen on first run of this format; an id written after a reorder performed by a
pre-upgrade build cannot be told apart historically, so it decodes through that frozen order rather
than an unknowable older one.

## [2.2.3] - 2026-12-01 (published; physical PS4 verification pending)

### Home degrades instead of emptying when one library is slow

`JellyfinBackend::getHomeHubs` built Next Up, then `/Views`, then one "Recently Added" request per
library inside a **single** try block. One library that timed out threw away every row already
built — Next Up included, which had already answered — so a single slow or half-configured library
emptied Home completely. Each request now fails on its own: the rows that arrived are delivered,
and the ones that did not are named (`home: N hub row(s), M library request(s) failed`) both in the
log and on the diagnostics line. An error is reported only when nothing at all could be produced.

### Failures now leave evidence

`HomeTab`'s error path logged nothing at all, so a captured run could not tell "no source answered"
from "the callback was lost". It now logs `home: failed after N ms: <error> (sources: …)`, the
counterpart of the existing success line, and writes the duration to the on-screen diagnostics.
`MediaCollection` logs every failed grid page the same way. The aggregated backend now counts
sources that fail in Continue Watching (it used to drop them silently) and reports
`aggregate: grid rendered N row(s) … F failed` for merged grids, remembering which source failed
across pages.

### The fan-out lifetime is now a tested unit

The one-shot completion counter that every unified load depends on moved to
`app/include/api/aggregate/fanout.hpp`: header-only, no borealis, one `done` per load, a deadline
thread that holds a strong reference, and one completion per source slot. `tests/test_aggregate_fanout.cpp`
(29 checks) pins all of it, including the exact regression — the caller dropping its reference
while a request is still in flight.

### Household restrictions got their single choke point

`app/include/cinema/profile_policy.hpp` decides whether a profile may see a title, and every unified
route now asks it — Home rows, Continue Watching, the merged library grid and search. The rules:

- a Kids profile **fails closed**: a title whose rating cannot be resolved (empty, "Not Rated", a
  provider label we do not know) is refused, never admitted;
- ratings are mapped from MPAA, TV, FSK and numeric age schemes, and an unrecognised scheme is
  treated as unknown rather than guessed at ("K-12" is a school grade range, not age 12);
- approved sources and libraries apply to every profile kind, and an item whose origin cannot be
  determined never slips through an allowlist;
- the default is an unrestricted adult profile, so nothing is filtered until a restricted profile
  is selected — this release changes no behaviour by itself.

`tests/test_profile_policy.cpp` pins all of it (58 checks). The profile selector and the PIN screen
that would set a non-default policy are not built yet.

### Every route that can show a title now asks the profile

`ProfilePolicy` was consulted by Home, Continue Watching, the merged grid and search. Everything
else bypassed it, including the two obvious ways round a Kids profile: opening a source's own
library in the sidebar, and playing an item straight from a deep link. A source's own grid and
section rows, episodes, My List, details and playback resolution are all gated now; playback refuses
a blocked item with a visible error rather than a silent no-op. A gated page stops reporting a
`TotalRecordCount` larger than what it returned, so the UI cannot page towards titles it will never
see. Still open before any parental-control claim: the profile model and selector that install a
non-default policy, PIN protection and per-profile history.

### The release job could not have published a 2.2.3 tag

Four defects in `cinema-ps4.yml`'s `release` job, each fatal at tag time:

- the release-notes step referenced `${version}`, which that step never sets, and `set -u` makes an
  unset variable fatal — the job died before publishing;
- the asset check asserted three assets ("2 packages + SHA256SUMS") while the build stages exactly
  one package and its checksums, so the job failed *after* the release had gone out;
- `prerelease: contains(ref_name, '-')` is true for every tag (`cinema-v2.2.3` contains a dash), so
  every release would have been marked a prerelease;
- the release was titled "GMCA Cinema" rather than this product's name.

The check now names the expected asset (`PS4flix-PS4-<cmake version>.pkg`), requires
`SHA256SUMS.txt`, and rejects a second `.pkg` — the duplicate-package ambiguity the old releases
suffered from.

### The `hang` capture scenario now tests the unified path

It configured a single source, and a single source never aggregates (`AppConfig::backend()` builds
the aggregator only for 2+ sources) — so the job asked for an `aggregate:` line that could not
exist. It now runs two sources, one stalling every `/Items` request and one answering, and asserts
the product invariants: partial Home rows from the answering source, the stalled library named, the
grid rendered, the stalled source named on the grid, and the app still alive at the end.

## [2.2.2] - 2026-12-01 (CI-built, not published)

### The startup crash found by the first real Linux frame

`AppConfig::getUser()` returned `*this->user`, and `checkLogin()` leaves that iterator at
`users.end()` whenever a server is remembered but no stored profile matches — precisely the
offline-shell branch in `main.cpp`. `MainActivity`'s first frame reads `getUser().server_id` while
applying the sidebar layout, so the app died in `readSidebarLayout` before drawing anything. A user
whose server was off at launch saw a blank/stuck startup, which is one plausible face of the
"endless loading" reports. Fixed by resolving the active profile by id and returning an empty profile
instead of dereferencing `end()`; the two Stremio addon lookups that used the iterator directly were
changed the same way.

### Desktop build fixes (needed by the new capture job)

- `version.cpp`: the non-PS4 update branch used a `tag` it never captured, so the desktop target
  could not compile at all. PS4 takes the other branch, which is why the package job never saw it.

### Verification

- Green `ui-capture` runs 46614408110 and 46616960226: desktop build, Xvfb + llvmpipe, mock Jellyfin,
  non-blank PNGs of Home, Movies and TV Shows (committed under `docs/ui-capture/`).
- `home: 3 hub row(s) in 456 ms`: the Home loaders terminated on their own; no watchdog fired.
- Package: `PS4flix-PS4-2.2.2.pkg` from run 46618825936 (artifact `PS4flix-PS4-21`),
  sha256 `f2eb32af28ebc17e554b898ae150d9321a6e1e101ed2723258d5e2016d05b3dd`, one package plus
  `SHA256SUMS.txt`.
- **Desktop only.** Not console-verified; no tagged release.

## [2.2.1] - 2026-12-01 (CI-built, not published)

### Loaders can no longer load forever

2.2.0 still hung on hardware. Three backend-side theories have now failed, so this build stops
relying on the backend always calling back:

- **The view owns a deadline.** `utils/load_watchdog.hpp` is a one-shot UI-thread timer owned by
  Home and by every library/catalog grid. If the success/error callback is dropped for any reason,
  the load *ends*: Home hides its spinner and shows what arrived, a grid shows a real error instead
  of skeleton cells, and both report the stage (`Home: no answer from sources after 12 s`). It is
  cancelled by the normal callback, so a slow-but-working source still completes normally.
- **Durations are logged** (`home: N hub row(s) in X ms`), so a console log or the next on-screen
  report can separate "slow" from "never".

### Updater hidden while the channel is unverified

There is still no published `cinema-v*` release, so "Check for updates" could only mislead (its
fallback path compares against upstream GMCA tags). The settings row is hidden and the automatic
per-launch check is disabled in `main.cpp`; `AppVersion::checkUpdate` and the PS4 update helper stay
compiled so the feature is restored by removing one guard when releases exist.

### One package per build

The workflow now produces **`PS4flix-PS4-<version>.pkg`** plus `SHA256SUMS.txt` and no longer ships a
second copy under the toolchain's content-id name.

## [2.2.0] - 2026-12-01 (CI-built, not published)

### PS4flix identity

- **The product is now PS4flix.** The PS4 home-screen name (`PS4_PKG_NAME`), the About screen title
  and the desktop window title read `PS4flix`; a new original wordmark (bold condensed, crimson
  `PS4` + white `FLIX` on near-black) replaces the inherited icon on the home screen
  (`app/platform/ps4/sce_sys/icon0.png`, `brand/` for the sources and the SVG).
- **Nothing that identifies the installation changed.** CMake project/binary `GMCACinema`, title ID
  `GMCX00000`, updater `GMCU00001`, data folder `/data/GMCACinema`, the IPC socket, the Plex/Jellyfin
  client id and the `cinema-v*` release channel are untouched, so saved accounts, settings,
  downloads and the updater keep working across the rename. The display name is a separate
  `AppVersion::getDisplayName()` precisely so nobody later "fixes" `getPackageName()` and orphans
  the `/data` folder.
- Attribution is unchanged: the app is still derived from GMCA / pleNx ← Switchfin (Apache-2.0), as
  `NOTICE` and the About screen state.

### Indefinite loading on Home, Movies and TV Shows (hardware-reported)

Alpha 2.1's pagination fix was necessary but not sufficient: hardware still hung. Two further root
causes were found by tracing the request lifecycle, and both are in this build.

- **The combined grid re-downloaded its whole prefix on every page.** Page N asked each source for
  rows `0 … N×pageSize` and merged them again, so cost grew quadratically with scrolling and each
  page paid a full fan-out — on a console that is a spinner that never ends. The merged prefix is
  now cached per section/query/page-size and each page fetches only rows no source has sent yet
  (`AggregatedBackend::GridCache`, bounded at 1500 rows). A source that errors ends its own rows and
  cannot stall the page.
- **An unresolved combined section silently asked source 0 for its entire library.** Opening Movies
  from the sidebar before Home meant the section catalog was not cached; the fallback then called
  `getLibraryGrid("", …)` — no section key — which a server answers with everything it has, page
  after page. It now resolves the catalogs once and retries, and a second empty result is a real
  error instead of an endless query.
- **Timeouts are now visible.** When a fan-out hits its deadline the app logs how many sources were
  silent and shows it on screen (`Home: 1 of 3 source(s) did not answer`) instead of just finishing
  quietly. This is the field diagnostic for the next hardware run.

### Not in this build

Source management screen, poster provider badges, detail attribution, category-bar layout at
720p/1080p, focus scrolling, progressive Home and the on-screen diagnostics panel are **not** in
2.2.0. They need a runnable UI to change safely and this iteration had none; the work is listed in
`docs/BACKLOG.md` (SRC-*, CIN-*) and planned in `ROADMAP.md` M3.

## [2.1.0] - 2026-12-01 (CI-built, not published)

### Unified library — stabilisation

- **Merged pages end.** A combined section used to report the sum of its sources' totals, an upper
  bound dedupe can only lower; a grid therefore kept asking for pages that could never exist. The
  total is now the merged count once every source has run out, and the sources' bound only while at
  least one is still sending full pages (`api/aggregate/window.hpp`).
- **Combined Home rows keep their rows.** "See all" on a row several sources fed asked one server
  for a key it never had — a 404, or half the row, and a page that never finished loading. The
  merged rows are remembered per hub key and served from there.
- **Watchlist/favourites are the household's, not one server's.** The list was identical whatever
  the selected connection was; it is now the union of every source's own list, deduped the same way
  as the library, with each entry routed to the source that owns it.
- **Cross-source downloads authenticate correctly.** A file of a non-preferred source is fetched
  with *that* source's headers (`Backend::authHeadersFor`), not the preferred server's.

### Why this mattered on hardware

Feedback from a GoldHEN PS4 on firmware 14.02: installation, launch and authentication work, but
identical watchlists and suggestions across server selections, slow or endless movie hubs, and
media with no provider identification made the unified library impossible to trust. This section
addresses the routing and pagination half; source management, attribution, category layout and
progressive loading are the remaining items in `docs/BACKLOG.md` (SRC-*, CIN-*).

### Documentation

- `AGENTS.md`: permanent household-hub goal, licence boundary, verification vocabulary.
- `ROADMAP.md`: renumbered milestones M1–M8 covering the permanent scope; evidence status corrected
  (nothing has been published yet).
- `docs/BACKLOG.md`: duplicate IDs fixed with area prefixes (AGG/LIV/FAM/QUA/CIN/SRC/PRF/YTB/TWT).
- `DEVELOPMENT-JOURNAL.md`: persistent journal, started.

### Verification for these changes

- L0: 44/44 standalone tests pass on Linux, including the new `tests/test_aggregate_window.cpp`.
- L1-partial: `api/aggregate/aggregated_backend.cpp` passes `g++ -fsyntax-only` against the real
  borealis headers with a stubbed `curl/system.h`. This is not a build.
- L1+L2: CI run [46592132216](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46592132216)
  built the PS4 package from commit `d8b439c0` (job `build-ps4` success; job `release` skipped, this
  was a branch push). Artifact `GMCA-Cinema-PS4-5`.
- **Not published:** no `cinema-v*` tag could be pushed from the build session, and none exists.
- No desktop run and no console run happened for this section. Treat everything above as
  CI-built and unverified on hardware.

## [2.0.0-alpha.2] - 2026-12-01 (CI-built, not published)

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

## [2.0.0-alpha.1] - 2026-12-01 (CI-built, not published)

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
