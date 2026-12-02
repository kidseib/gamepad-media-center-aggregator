# GMCA Cinema — development journal

Running log, newest first. Purpose: a new session can resume from here without re-deriving what
was already learned. Every entry states what was **tested**, what was only **read**, and what was
**not possible** — the words are the ones defined in `AGENTS.md`.

---

## 2026-12-01 — 2.2.4: playback routing is source-qualified

### The two named runs, read before changing code

- `cinema-ps4` run [46772449573](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449573):
  `build-ps4` concluded success and staged the package; `release` was skipped (branch push, not a
  tag). Nothing was downloaded or checksummed this session, so this is CI-built, not verified bytes.
- `ui-capture` run [46772449555](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449555):
  `happy`, `hang` and `slow` all concluded success; `desktop-capture (unavailable)` was still inside
  `Install desktop dependencies` when checked. That is a stuck runner step, not a product failure —
  a rerun is the fix, and nothing in this increment claims it passed.

### The defect this fixes (mission priority 1)

`AggregatedBackend::resolvePlayback` found the source for a file with `routes.find(partKey)` — the
**path alone** — and `rememberRoute` wrote `routes[partKey] = Route{child, itemId}`. Two authorized
servers that keep the same layout (the same NAS mount, a mirrored drive, a re-import) serve the same
relative path, so the second row merged replaced the first. Clicking a film could then ask the other
server for a path only it does not serve: a 401/404 on play, or the wrong server's file.
`downloadUrl` and `authHeadersFor` read the same map, so downloads and cross-source credentials
collided identically.

### Change

- `app/include/api/aggregate/route_table.hpp` (new): `RouteTable` keys routes by **(path, source)**.
  `find(key, prefer)` returns the clicked row's source even when another source has that path;
  without a hint it answers only when the path is unambiguous (`only`); re-recording the same
  (path, source) refreshes the item id instead of duplicating the source; bounded at 8192 paths.
- `aggregated_backend.cpp`: `rememberRoute` writes through the table; `resolvePlayback` prefers the
  clicked row's source and uses its own native id, keeps the registering item id when a merged row's
  alternate version comes from another source (logged), and falls back to the row's own source with a
  warning when the path is ambiguous. `downloadUrl`/`authHeadersFor` use the unambiguous route or the
  preferred source, reporting the ambiguity instead of using the server recorded last.
- `aggregated_backend.hpp`: `routes` is now the source-qualified table.
- `tests/test_playback_route.cpp` (new): 24 checks.

### Audit follow-up (same increment)

A first audit of the change found the collision fixed for playback but still live for **downloads**:
`DownloadManager` asked `downloadUrl(partKey)`/`authHeadersFor(partKey)` with the bare path, so a
download started from a non-preferred server's row could still be built from the wrong source. Fixed
by making the source explicit on the backend interface:

- `media::Backend::sourceOf(itemOrPartKey)` returns the source an id belongs to (-1 = unknown;
  defaults keep every single-source backend unchanged), and `downloadUrlFor(partKey, child)` /
  `authHeadersFor(partKey, child)` carry it into the URL and the credentials.
- `AggregatedBackend` answers `sourceOf` from the `agg:<child>:<native>` prefix and routes the two
  lookups through the same table with that hint.
- `DownloadManager::buildDownloadUrl` and the pre-transfer header lookup now pass
  `sourceOf(item.itemId)`, so a queued merged row downloads from its own server.
- An id with **no** source qualifier now routes to the first source that actually serves the path
  (`RouteTable::firstOwner`) instead of assuming the preferred source has the file, and says so.

A second audit found the download lookup still initialised from the preferred source and only used
the hint when the table remembered the path — and the table clears itself when it overflows, so a
large library would still download from the wrong server. Fixed by making the hint authoritative and
bounded (`RouteTable::childFor`): a hint that names a configured source wins even when the table has
no entry, an out-of-range hint (a saved id for a removed source) falls back to the preferred source,
and only a hint-less ambiguous path uses the preferred source — logged. `sourceOf` now also rejects
an out-of-range decoded source.

A third audit checked CI rather than the working tree and found the increment **did not build**: at
`f62ec12d`, `build-ps4` failed at "Build PS4 package" and all four capture jobs at "Build (desktop)",
because `doDownload`'s worker lambda never captured `item`
(`app/src/utils/download.cpp:494: 'item' is not captured`). Fixed by reading the source once before
`submit` (`const int sourceChild = backend.sourceOf(itemId)`) and passing that copy. The same audit
showed a fallback key can name a path the hinted source does not serve, so `RouteTable::childFor`
now resolves a known path to a source that actually serves it when the hint does not, and only
falls back to the hint when the table has no entry at all.

Re-checked locally: the route test is now 36 checks, the L0 suite is 47/47. Then CI on the fix
(`e8fde4de`) turned green: `cinema-ps4` run 46777122571 built and uploaded the PS4 package (`release`
skipped, as designed for a branch push) and `ui-capture` run 46777122443 passed **all four** desktop
scenarios — happy, slow, hang and unavailable. That is CI-built plus desktop-captured, and still not
console-verified.

### Verification actually run here

- **logic-tested:** `tests/test_playback_route.cpp` builds with `g++ -std=gnu++17 -Wall -Wextra` and
  passes all 24 checks; the whole L0 suite is **47/47**.
- **Not run here:** no desktop build (this workspace has no cmake, SDL or libmpv), no screenshots, no
  PS4 package, no console. A `-fsyntax-only` of `aggregated_backend.cpp` stops at
  `curl/system.h`, which this image does not ship (the same limitation recorded for 2.2.3); the
  changed translation unit is compiled by CI instead.

### Next

1. Push this branch, open it against `cinema-development`, and confirm the `cinema-ps4` build.
2. Rerun the stuck `unavailable` capture job; then the SRC-01 Sources screen on top of this route.

---

## 2026-12-01 — 2.2.3: why the `hang` capture job failed, and the defect it was hiding

### What the failing run actually proves

Run `46626227832`, job `desktop-capture (hang)`, failed only at "Check the scenario's evidence in
the log". I read its artifacts instead of guessing (`/tmp/backtrace.txt`, `/tmp/app-log.txt`,
`/tmp/mock-jellyfin.log`, the seven PNGs):

- `AppConfig::backend()` builds an `AggregatedBackend` **only when more than one source is
  configured**. The `hang` job seeded one source, so the app ran the plain `JellyfinBackend` and no
  `aggregate:` line could ever be printed. The assertion asked for `aggregate: .*deadline` or a
  `watchdog fired` line, in a configuration that cannot produce either. **The scenario, not the
  app, was wrong.**
- The app was **not frozen**. `01-home-after-deadline.png` shows the error dialog and the
  diagnostics line `Home · error: Timeout was reached`; `04-movies-after-deadline.png` shows
  `Unable to load / Timeout was reached` and `Movies · error after 3.29 s`. The gdb backtrace taken
  at +11 s has the main thread in `Application::frame()` — rendering, not blocked on a socket.
  Every request simply hit the 3 s `HTTP::TIMEOUT` budget.

### The real defect the trace exposed

`JellyfinBackend::getHomeHubs` composes Home from Next Up, then `/Views`, then one "Recently Added"
request per library — **all inside one try block**. One library timing out threw away every hub
already built, Next Up included, which had already answered. A single slow or half-configured
library therefore emptied the most visible screen in the product instead of degrading it. This is
exactly the "available sources render progressively" requirement, failing.

A second, smaller defect: `HomeTab`'s error callback logged **nothing**. The app log for the whole
`hang` run contained no line saying Home had failed, so a captured run could not tell "no source
answered" from "the callback was lost" — the ambiguity that cost three iterations before.

### What changed

- `app/include/api/aggregate/fanout.hpp` (new): the one-shot completion counter extracted from
  `aggregated_backend.cpp`, header-only and borealis-free so its lifetime rules are testable. Each
  `slot()` completes at most once, the deadline thread holds a strong reference, `done` runs exactly
  once. `aggregated_backend.cpp` now uses it and reports through one `reportFanout()`.
- `jellyfin/backend.cpp`: each Home request fails on its own; the rows that arrived are delivered,
  the rest are logged (`home: N hub row(s), M library request(s) failed`) and shown on the
  diagnostics line; an error is reported only when nothing at all could be produced.
- `aggregated_backend.cpp`: `getContinueWatching` counts failed sources instead of swallowing them;
  the combined grid logs `aggregate: grid rendered N row(s) … F failed` and remembers which source
  failed across pages.
- `home_tab.cpp` / `media_collection.cpp`: failure paths log stage, duration and error.
- `tests/test_aggregate_fanout.cpp` (new, 29 checks): all-answered, deadline, late child,
  owner-gone (the actual regression), no-deadline, duplicate tick.
- Harness: the `hang` job now runs **two** sources (`:8096` stalls `/Items`, `:8097` answers) and
  asserts the product invariants — partial rows from the answering source, the stalled library
  named, the grid rendered, the stalled source named on the grid, app alive at the end.
  `seed-config.sh` takes a fourth argument for a second reachable source; `run_desktop.py` now
  leaves the app running as the scenarios always claimed, so CI's gdb step has a live process.

### Verification

- **logic-tested:** 45/45 `tests/test_*.cpp` pass on Linux with `g++` 14.
- **syntax-checked:** the four modified sources parse against real borealis headers.
- **Not run here:** no desktop build (no cmake/SDL/libmpv in this container), no screenshot, no PS4
  package, no console. The next CI run is the first evidence for the harness change.

### Second increment: the parental-control choke point

With no write access to the remote this session (see below), the next milestone was chosen for what
could be *verified here*: the profile decision point is pure logic, so it can be fully tested on the
host even though the screens that drive it cannot be.

`cinema/profile_policy.hpp` answers one question — may this profile see this title — and every
unified route now asks it (Home, Continue Watching, merged grid, search). The design decision worth
recording: **fail closed on an unknown rating**, because "we could not tell" is the case an
attacker benefits from, and providers disagree on vocabularies. Equally deliberate: an adult profile
is *not* age-gated, because a household profile without a PIN is not a parental control and gating
it would only make the feature look broken. Approved source/library lists are curation and apply to
both kinds; an item whose origin cannot be resolved never matches a non-empty allowlist.

`tests/test_profile_policy.cpp` — 58 checks, including the rating vocabularies, the unknown-rating
refusals, the inclusive age boundary, and the "an item of unknown origin cannot pass an allowlist"
case. `applyPolicy`/`applyPolicyToHubs` short-circuit on `unrestricted()`, so with today's default
policy the merged output is byte-for-byte what it was.

### Third increment: closing the bypasses, and a release job that could not run

Two findings, both from reading rather than guessing.

**Access checks.** The policy was wired into four routes; a Kids profile could still reach anything
through "open this source's own library" or a deep link into details, and could still *play* a
blocked title. All of those are gated now, playback included (it throws, which the player already
turns into a visible error). The `gated()`/`gatedHubs()` wrappers are identity functions when the
policy is unrestricted, so the cost on today's default path is one `if`.

**The release job.** `cinema-ps4.yml`'s `release` job could not have published a 2.2.3 tag at all:
`${version}` is unset in the notes step and `set -u` kills the job there. Even past that, the asset
check demanded three assets while the build stages two, and `contains(ref_name, '-')` marked every
tag a prerelease because the tag itself contains a dash. I ran the rewritten shell locally — the
notes step exits 0 and names the right file; the check passes for one package and fails for two or
for a missing checksum file. This is the difference between "CI is green" and "the release works",
and it is exactly the kind of thing a green branch build never exercises, because the `release` job
only runs on a tag.

### Verification without CI: how far this box can actually go

No cmake, ninja, SDL2, libmpv, Xvfb or docker here, and the GitHub credential is read-only, so no
CI run and no package are possible. What *is* possible, and was done:

- **a full type-check sweep** of all 106 `app/src` sources against the real borealis + lunasvg
  headers: 85 pass; the other 21 stop only at headers this container lacks (`mpv/client.h` ×15,
  `curl/curl.h` ×5, `libtorrent` ×1). Zero code errors. (The sweep also proves the borealis patches
  matter: without `scripts/patches/borealis-fixes.patch` four files fail on methods the patch adds.)
- **a clean-room replay**: fresh `git clone --depth 1` of `origin/cinema-development`, `git am` the
  delivery patch, run every L0 test — 46/46 pass, and the resulting tree hash equals this
  workspace's. The bundle reproduces the work exactly.

### Blocked: no write access to the remote

`git push` returns `403` for every available credential (`GITHUB_TOKEN` has `contents: read`; the two
git-credential tokens answer `401`). The API confirms the *user* has admin on the repository, so this
is a token-scope limit, not a permissions problem to work around. Per the mission's fallback the
commit is preserved locally and a patch, a changed-file manifest and a source ZIP were produced in
`../ps4flix-2.2.3-delivery/`. Nothing is pushed, so no CI run exists for either increment: the code
is logic-tested and syntax-checked here, and **nothing more**.

### Honest limit

The aggregate deadline (8 s) cannot be reached by a slow server, because every request gives up at
3 s. It is a net for a *lost callback*, and it is now covered by an L0 test rather than by the
capture job.

---

## 2026-12-01 — iteration 1: audit of the unified library, Alpha 2.1 stabilisation

### Objective

Turn the GoldHEN 14.02 report into causes, fix the routing/pagination class of bugs, and put the
permanent plan (goals, milestones, backlog IDs, licence position) in the repository. Publish an
installable Alpha 2.1 package if CI can produce one.

### Evidence gathered before changing anything

- `cinema-development` head: `3012f2d` "feat(cinema): Alpha 2 unified library across every
  configured source".
- CI run **46586001683**: workflow `cinema-ps4`, event `push`, conclusion **success**; job
  `build-ps4` succeeded (build → stage → upload-artifact); job `release` was **skipped**.
- `GET /repos/kidseib/…/releases` → **empty**; `GET /releases/tags/cinema-v2.0.0-alpha.2` → **404**.
  So Alpha 2 was **CI-built, not published**. Both changelog sections were relabelled accordingly.
- The console report (firmware 14.02): install, launch and authentication work; identical watchlists
  and suggestions across server selections; categories invisible/broken/off-screen; movie hub very
  slow or endless; media with no provider identification.

### Root causes found by reading the code

1. **Merged pages never ended.** `getLibraryGrid` on a combined section set
   `TotalRecordCount = Σ sources' totals`. Dedupe can only remove rows, so that sum is an upper
   bound; the grid kept requesting pages that could not exist.
2. **"See all" on a combined Home row.** `getHomeHubs` merges hubs across sources but the surviving
   hub keeps the *first source's* key. `getHubPage` then asks that one server for a key it never had
   (404, or half the row). The merged Continue Watching row used `home.continue:all`, which is not a
   path any server understands at all. Both produce a page that loads and never finishes.
3. **Watchlist identical across connections.** `listWatchlist` was hard-wired to child 0 (the
   preferred source), so changing the active connection could not change the list — which reads as
   "the connection switcher does nothing".
4. **Downloads of a non-preferred source used the wrong credentials.** `download.cpp` took
   `backend().authHeaders()`, and the aggregator answered with the preferred source's headers while
   the URL came from the owning source.

### Changes made

- `app/include/api/aggregate/window.hpp` (new): `combinedTotal`, `pastLastRow`, `sourceWindow` —
  the pagination rule in three pure functions.
- `aggregated_backend.cpp`:
  - merged pages report an honest total and terminate;
  - combined hubs are remembered (`rememberHub`) and their "see all" is served from the merge
    (`serveMergedHub`), including the combined Continue Watching row, now keyed `agg:all:continue`;
  - `listWatchlist` fans out to every source and merges (union, deduped, routed);
  - `authHeadersFor(partKey)` routes credentials by the part's owning source.
- `app/include/api/backend.hpp`: `authHeadersFor(partKey)`, defaulting to `authHeaders()`.
- `app/src/utils/download.cpp`: uses `authHeadersFor(partKey)`.
- `tests/test_aggregate_window.cpp` (new, 14 checks).
- Documentation: permanent goal + licence boundary + verification vocabulary in `AGENTS.md`;
  renumbered milestones M1–M8 in `ROADMAP.md`; `docs/BACKLOG.md` with unique area-prefixed IDs;
  `docs/PROVIDERS.md` (Playtube is GPL-3.0 → native YouTube, no code reuse); changelog status
  corrections and a `[2.1.0]` section.

### Verification actually run

- **L0: 44/44 standalone tests pass on Linux**, compiled directly with `g++` (the documented
  non-macOS path; `tests/run.sh` is macOS-only). Includes the new window test and the existing
  match/merge/order tests.
- **Syntax check (not a build):** `aggregated_backend.cpp` parses with `g++ -fsyntax-only` against
  the real borealis headers with a stubbed `curl/system.h`.
- **Not run:** desktop build (this container has no cmake and cannot install packages — no root),
  desktop screenshot, PS4 package, console. The PS4 package is CI's job.

### Packaging

- Commits `e664c48a` (fix), `935cb9c2` (docs), `d8b439c0` (version 2.1.0) pushed to
  `cinema-development`; `git ls-remote` confirmed the branch at `d8b439c0`.
- CI run **46592132216** (`cinema-ps4`, run #5): **success**. `build-ps4` succeeded end to end
  (Apply borealis patches → Install PS4 dependencies → Build PS4 package → Stage release assets →
  upload-artifact); `release` was **skipped** because the push was to a branch, not a tag.
- Artifact: **`GMCA-Cinema-PS4-5`**, 100 586 952 bytes, expires 2027-03-01, downloadable from the
  run page while signed in to GitHub.
- **Tag push is not possible from this environment**: `git push origin cinema-v2.1.0` fails with
  "could not read Username for 'https://github.com'" — the cloud session has credentials for branch
  pushes only, through the integration. So this release is **CI-built and packaged, not published**.
  A `cinema-v2.1.0` tag exists locally and must be pushed by a session that can authenticate as the
  owner; the release job will then publish the package, the checksums and this changelog section.

### Decisions and why

- **Profiles before IPTV** (approved): IPTV, YouTube and Twitch are born behind the permission gate
  rather than retrofitted, because an unguarded new source type is exactly the bypass M4 forbids.
- **YouTube native, not a Playtube handoff**: Playtube is GPL-3.0 and Cinema is Apache-2.0, so its
  code cannot be linked in; a native request layer keeps one product. Its fragility is documented,
  not hidden (`docs/PROVIDERS.md`).
- **Twitch stays feasibility-gated**: no claim until the token path is proven.

### Left open (next iteration, in priority order)

1. Source management screen (SRC-01/02) and "never fall back silently" (SRC-04).
2. Provider badges and detail attribution (SRC-03).
3. Category bar visibility/overflow at 720p/1080p and focus scrolling (CIN-01/02/03) — these need a
   runnable UI; the harness here is macOS-only.
4. Progressive Home with per-source deadlines and terminating loaders (CIN-04/05/06).
5. First real tag (`cinema-v2.1.0-*`) with a published package and checksums (QUA-01).

## 2026-12-01 — 2.2.0: PS4flix identity, and the real cause of the endless library

### Hardware feedback that changed the diagnosis

Alpha 2.1 (package `GMCA-Cinema-PS4-6`) still hangs indefinitely loading the main library, Movies and
TV Shows. Search and playback work (playback sometimes times out first). So the Alpha 2.1 theory —
"the merged page reported a total dedupe could never reach" — was necessary but **not sufficient**.
Both earlier fixes are kept; this entry records what else was wrong.

### Root causes found by tracing the lifecycle

1. **Quadratic prefix re-fetch in the combined grid.** `getLibraryGrid("agg:all:<kind>")` asked every
   source for rows `0 … start+size` on *every* page and re-merged them. Page 10 with page size 60
   pulled 600 rows per source to show 60. On a PS4 over Wi-Fi that reads as a loader that never ends,
   and it gets worse the further the user scrolls. Now the merged prefix is cached
   (`AggregatedBackend::GridCache`, keyed by section + query + page size, bounded to 1500 rows) and a
   page fetches only `[fetched, need)` per source. Cost is linear in rows scrolled.
2. **Unresolved combined section fell through to "the whole library".** The section catalog
   (`sectionsByChild`) is filled by `listSections`, which the Home screen triggers. Opening Movies
   directly from the sidebar therefore found no tasks, and the old fallback called
   `getLibraryGrid(native /* empty */, …)` on source 0 — Jellyfin answers an empty parentId with the
   entire library, page after page. It now calls `listSections` once and retries, with a guard so a
   second empty result reports `no catalog for this section` rather than looping.
3. **Silent timeouts.** The fan-out deadline delivered partial results without saying anything. It now
   logs `aggregate: <stage> timed out after <ms>ms; n/m source(s) silent` and shows the same line on
   screen, so the next console run can name the stalled stage without FTP.

### PS4flix identity (design reference reviewed)

The attached reference is a Netflix/Hulu-style console interface: black ground, condensed wordmark
(`PS4` white, `flix` red), red primary buttons, top navigation, hero art, carousels with red progress
bars, poster rows. Implemented in this build: the name (`PS4_PKG_NAME`, About, window title) and
original artwork (condensed bold wordmark icon at 512 for `sce_sys/icon0.png`, matching 1920×1080
`pic0.png`, sources in `brand/`). **Not implemented**: the hero, the carousel layout, the top
navigation restyle and the reference's blue film-strip mark (this build keeps the red/white wordmark,
an original mark rather than a copy). Those are layout work that needs a runnable UI; see below.

### Verification actually performed

- L0: all 44 `tests/test_*.cpp` compile and pass on Linux (`-I library/borealis/library/include` and
  the vendored nlohmann path; `tests/run.sh` is macOS-only as written).
- `aggregated_backend.cpp` passes `g++ -fsyntax-only` against real borealis headers
  (`-DBRLS_RESOURCES` stub, `curl/system.h` stub for `curl_off_t`).
- **No desktop build, no screenshot, no console run.** This container has no cmake/SDL/libmpv and
  cannot install system packages, so no UI was rendered or clicked. Every UI claim in this entry is
  design work, not verified behaviour.

### Next

1. Console-test the two fixes with two providers plus one unavailable source; the on-screen timeout
   line says which stage stalled if it still hangs.
2. UI: hero + carousels + top navigation per the reference, provider badges, detail attribution.
3. A Linux capture path for the UI (container CI job with Xvfb + llvmpipe) so layout work stops being
   blocked on macOS.

### Evidence for this build (CI, not hardware)

- Run **46597557099** (`cinema-ps4` #8), commit `6b3561ae`: **build-ps4 success** (borealis patches →
  PS4 dependencies → build → stage → upload), **release skipped** (branch push, not a tag).
- Artifact **`GMCA-Cinema-PS4-8`**, 133,063,226 bytes, sha256
  `2e65b0884188be903640532f5d833940a3eacae6319255f9ff81816fea156306`, expires 2027-03-01.
- This is **CI-built and packaged**. It is not published, not installed and not console-verified.
  The two fixes above are syntax-checked + the L0 suite is green; whether they end the hardware hang
  can only be answered by the next console run, and the on-screen timeout line is what to report.

## 2026-12-01 — 2.2.1: stop trusting the callback

### What the hardware says, and what it costs the earlier diagnosis

2.2.0 still hangs on Home, Movies and Shows. That is the third backend-side theory to fail
(2.1.0 honest totals, 2.2.0 quadratic paging + section resolution). I am no longer willing to call
aggregation "the cause": three fixes aimed at the same place and the symptom survived.

### What was ruled out this iteration (by reading, not by running)

- **`brls::sync` cannot deadlock on the UI thread**: `Threading::sync` only appends to a queue under a
  mutex (`library/borealis/library/lib/core/thread.cpp`); it never waits.
- **The aggregated fan-out is armed**: the constructor default is `deadlineMs = 8000`, so every
  aggregated verb has a timer even though a branch push may never have exercised it on hardware.
- Therefore an endless spinner in Home is *not* explainable by the aggregated deadline; it means the
  callback that hides the spinner never ran. That can be a child backend that never answers, an
  `ASYNC_TOKEN` guard invalidated by a detached view, a request lost in the pool, or a UI state that
  shows the spinner and then re-enters `doRequest`. I could not distinguish these without a console.

### What changed

- `app/include/utils/load_watchdog.hpp` (new): one-shot `brls::delay` deadline owned by the view.
  Armed when a load starts, disarmed by the normal callback, fires on the UI thread otherwise.
- `home_tab.cpp`: Home arms 12 s, disarms in success **and** error, hides the spinner on stall and
  reports `Home: no answer from sources after 12 s — showing what arrived`; logs hub count + duration.
- `media_collection.cpp`: the library grid and the Stremio catalog grid arm 15 s and, on stall, call
  `setError("Timed out: …")` — a grid can no longer show skeleton cells forever.
- `setting_tab.cpp` + `main.cpp`: update check hidden, automatic check disabled, code retained.
- `CMakeLists.txt` 2.2.1; workflow emits one `PS4flix-PS4-<version>.pkg`.

### Honest limits of this change

- It guarantees the *UI* terminates; it does not by itself make the backend answer. If the hang was a
  deadlock inside a provider backend, the user now sees an error instead of a spinner, which is the
  evidence needed to fix the real thing.
- Diagnostics are a toast + log line, **not** the persistent on-screen panel the mission asks for.
  A persistent panel needs a styled view, and I still have no way to render one here.
- No UI redesign work this iteration: hero, carousels, top navigation, badges, source management and
  category/focus fixes remain open (they need a runnable UI, see the capture-path plan).

### Verification

- `home_tab.cpp`, `media_collection.cpp`, `aggregated_backend.cpp`: `g++ -fsyntax-only` against real
  borealis headers.
- L0: all 44 tests pass.
- CI + package: see the "Evidence" section below once the run completes.

### Evidence for 2.2.1 (CI, not hardware)

- Run **46601699715** (`cinema-ps4` #10), commit `07ddd63a`: **build-ps4 success**, `release` skipped.
- Artifact **`GMCA-Cinema-PS4-10`**, 66,531,687 bytes, sha256
  `85b6e2d2da3717588e234c853149350a516a624329c0256b125fb6b596d40186`.
  It is roughly half the previous size **because it now carries one package**, which is the
  duplicate-package fix working; the package itself is `PS4flix-PS4-2.2.1.pkg`.
- Next commit renames the artifact itself to `PS4flix-PS4-<run>` (the workflow label lagged the product).
- Still **CI-built, not published, not installed, not console-verified**. The watchdog is the one
  change in this build whose effect a console run can prove: if Home still hangs with no spinner and
  no toast after ~12 s, the bug is not a dropped callback and the next suspect is the UI main loop
  itself (a blocked frame), which the log line `home: N hub row(s) in X ms` will also show.

## 2026-12-01 — 2.2.2: PS4flix renders on Linux in CI (the end of blind UI work)

### Why this came before any layout change

Three consecutive browsing fixes (2.2.0 pagination, 2.2.1 watchdog) were shipped without ever
seeing the interface: this container has no cmake, no SDL/libmpv and no root, so there was no way
to render a frame. Every layout claim rested on reading XML. That had to end before another pixel
of design work.

### What exists now

- `.github/workflows/ui-capture.yml` — a **second, independent job** on `ubuntu-latest`. It installs
  its own dependencies, applies the borealis patches, configures the desktop target
  (`-DPLATFORM_DESKTOP=ON -DUSE_GLFW=ON -DUSE_GL3=ON -DUSE_TORRENT=OFF`), builds the real app
  binary, starts `Xvfb :99` at 1920x1080 with Mesa llvmpipe software GL, runs a mock Jellyfin on
  :8096, seeds a desktop config, drives the UI, verifies every frame is non-blank
  (`standard_deviation > 0.02`), and uploads the PNGs plus every log as a run artifact.
  The PS4 package workflow is untouched, so this loop never rebuilds the console package.
- `scripts/ui-audit/run_desktop.py` — Linux/X11 sibling of the macOS `ctl.py`, same scenario format:
  xdotool keys, `xwininfo`/`import`/`ffmpeg` capture with fallbacks, a hard timeout on every X call,
  and a diagnostics dump (window tree, geometry, app stdout/stderr, mock request log) into the
  artifact so a failed run explains itself.
- `scripts/ui-audit/mock_jellyfin.py`, `seed-config.sh`, `scenarios/ps4flix-desktop.txt` — a
  deterministic library (4 resume items, Next Up, 8 movies, 4 shows) with one signed-in profile,
  `app_theme=dark`, `app_ui_scale=720p`.

### The nine runs, and what each one actually taught

| Run | Result | Cause, and fix |
|---|---|---|
| 46604392958 | red at "frames are real" | `cmake --build ... \| tail` and `\|\| echo` swallowed the exit status; the build had never run. `pipefail` + `tee build.log` + an explicit binary-existence step. |
| 46605221420 | configure OK, build red | borealis's GLFW backend calls its fork's extensions (`GLFW_IME`, `glfwTouchInputSupported`, preedit callbacks). A distro `libglfw3` can never compile it: dropped `-DUSE_SYSTEM_GLFW` (cmake fetches the fork) and installed the X11 headers. Commit `8a7165f4`. |
| 46606118041 | build red in `version.cpp` | `app/src/utils/version.cpp:590` uses `tag` inside a lambda that never captured it. PS4 builds take the `#ifdef` branch above, so the package job never saw this. Commit `d3c3b8f7`. |
| 46606968129 | capture hung 300 s, no frames | `xdotool windowactivate --sync` waits for a window manager reply and Xvfb runs none: the driver blocked before the first shot. Every X call now has a timeout, focus uses `windowfocus`, capture prefers the root window, and frames are validated before being kept. Commit `1e9f6033`. |
| 46609120785 | one blank PNG, app vanished | The GLFW window existed at +2 s and was gone by +5 s; the log stopped right after `version: mpv v0.41.0`. A capture cannot diagnose a dead process, so the app moved under gdb. |
| 46610812546 | 0 children under root | `xwininfo -root -tree` proved the process had died, not that drawing was broken. `gdb` started reporting signals, and the exit status went into the diagnostics. Commit `2b947f81`, `206dcb60`. |
| 46612708045 | **root cause found** | `SIGSEGV` in `readSidebarLayout` ← `MainTabFrame::computeLayout` ← `applySidebarLayout` ← `MainActivity::onContentAvailable()`, i.e. the first frame of the main screen. `AppConfig::getUser()` returned `*this->user`, and `checkLogin()` leaves that iterator at `users.end()` whenever a server is remembered but no stored profile matches — which is exactly the offline-shell branch in `main.cpp`. Fixed in `5ef5c50b` by resolving the active profile by id and returning an empty profile instead of dereferencing `end()`; the two Stremio addon lookups that used the iterator directly were changed the same way. |
| 46614408110 | **green** | Real frames at last: Home with Continue Watching and Next Up, focus ring, footer hints. Two cosmetic problems: `app_theme` defaults to `auto`, which the runner resolves to light, and the route started inside Home's content so Down scrolled Home instead of visiting the sidebar. Commit `23f4881f`. |
| 46616960226 | **green** | Dark theme and all three browsing screens captured. This is the run the evidence below cites. |

### What the captured frames show (run 46616960226, commit `23f4881f`)

Committed under `docs/ui-capture/2026-12-01-run-46616960226/`:

- `01-home.png` — dark charcoal chrome, cyan focus ring on the first Continue Watching card,
  a 7-icon sidebar rail with the active icon in cyan, **Continue Watching** (Arrival 2016, Blade
  Runner 2049 2017, Children of Men 2006, Dune: Part Two 2024) with cyan progress bars, then
  **Next Up**, and the footer hints `Options / Refresh / Back / Open`.
- `03-movies.png` — the Movies tab: the top filter strip **Movies · Suggestions · Collections ·
  Genres** with Movies selected, and a poster grid (Arrival, Blade Runner 2049, Children of Men,
  Dune: Part Two, Heat) continuing past the fold with a visible scrollbar.
- `04-shows.png` — the TV Shows tab: filter strip **TV Shows · Suggestions · Genres** and a grid of
  Andor, The Last of Us, Severance, Fallout.

Posters are the app's own placeholder tiles, not artwork: the mock's image endpoint returned bytes
the decoder rejects. Every `Images/Primary` request still went out (see below), so the failure is in
the mock's image payload, not in the app's image path. Also visible: **Andor appears twice** in the
TV Shows grid, which is a mock-data duplicate worth confirming against a real server before calling
it an app bug.

### Request-lifecycle evidence (the same headless session)

- Startup, in order: `GET /System/Info`, `/System/Info/Public`, then the parallel Home fan-out —
  `/Users/mock-user/Items/Resume`, `/Shows/NextUp`, `/Users/mock-user/Views`,
  `/Users/mock-user/Items/Latest?ParentId=lib-movies` and `?ParentId=lib-shows`, followed by per-item
  `Images/Primary` requests.
- `home: 3 hub row(s) in 456 ms` (504 ms in the previous run) — **the loaders terminated on their
  own**; the 12 s Home watchdog never fired, and no timeout toast or error state appeared.
- Entering Movies and Shows issued `/Users/mock-user/Views` again and six `/Users/mock-user/Items`
  grid queries; both grids drew rows and a scrollbar, so the aggregation path answered for both
  libraries.
- The main loop kept running the whole session: nine key events were delivered, the focus ring moved
  between cards and sidebar items, and the process was still alive when CI attached gdb at the end.

### Honest limits

- This is the **desktop** build under llvmpipe, not a PS4. It proves the UI renders and the
  request lifecycle terminates against a fast local server; it does **not** prove the 2.2.0 hardware
  hang is fixed. It does, however, hand the hardware question a real suspect it did not have before:
  that `getUser()` crash happens at startup with a remembered-but-unreachable server, i.e. exactly
  the state a console is in when its server is off, and a segfault there looks like "stuck on the
  loading screen" to a user.
- No console verification, no PKG built from this commit yet.
- The mock poster payloads are unreadable, so artwork rendering is still unverified visually.
- Slow/unavailable-source behaviour was not exercised this iteration; `MOCK_HANG`/`MOCK_DELAY`
  knobs exist in `mock_jellyfin.py` for the next pass.

### Package for this commit (CI-built, not console-verified)

- Run **46618825936** (`cinema-ps4` #21), commit `0ed2e65e`, job `build-ps4` **success**;
  `release` skipped (no `cinema-v*` tag exists).
- Artifact **`PS4flix-PS4-21`** (66,531,688 bytes) contains exactly two files:
  `PS4flix-PS4-2.2.2.pkg` (67,108,864 bytes) and `SHA256SUMS.txt`.
  `sha256sum -c` on the downloaded artifact reports **OK**;
  `f2eb32af28ebc17e554b898ae150d9321a6e1e101ed2723258d5e2016d05b3dd`.
- This package carries the `getUser()` startup fix, so it is the first build anyone can put on a
  console to test whether "stuck on the loading screen" was that crash.

## 2026-12-02 — source-scoped libraries and an honest partial-load line

SRC-02/SRC-04 close their remaining UI gap without reopening SRC-01:

- `GridQuery::sourceId` scopes a combined grid to one configured source by stable id. The aggregate
  keeps only that child's libraries of the requested kind and pages that source alone; the scope is
  in the grid cache key, so an old unfiltered page cannot be served under a filter. The Y filter
  dialog on All movies / All shows carries the picker; the choice is per library and falls back to
  all sources when the saved source is gone.
- `AggregatedBackend::gridReport` records per-source reply/failure flags for the loaded window;
  `aggregate::gridCoverageNote` renders one diagnostics line that separates "did not answer" from
  "switched off", collapses several names into a count, and stays silent when the load is whole.
- The movie detail page names the servers carrying a title and the provider the selected version
  will play from (merged titles only). Version labels already carried the server name.

Evidence: `tests/test_grid_source_filter.cpp`, 32 checks; full L0 54/54. The screen has not been
captured and no console ran it; the mock-server capture job is the next visual check.
