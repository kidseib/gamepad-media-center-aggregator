# PS4flix — progress checkpoint

Purpose: a session that is interrupted (authentication failure, usage limit, closed tab) can be
resumed from this file alone. It records what is **done and verified**, what is **in flight**, what
is **blocked**, and the **exact next action**. Verification words are the ones defined in
`AGENTS.md` (logic-tested / syntax-checked / CI-built / packaged / published / console-verified).

---

## Where we are

| | |
|---|---|
| Repository | `kidseib/gamepad-media-center-aggregator` |
| Branch | `ps4flix-freebuff` (work branch, based on `cinema-development` `c54a8c7c`; `torrent-engine` is never touched) |
| Current code HEAD | `eb3d73cb` — SRC-01 code and Sources capture are green on both workflows; only docs follow it |
| Latest evidence | `cinema-ps4` [46801040241](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46801040241) and `ui-capture` [46801040318](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46801040318), both success, five desktop scenarios including Sources |
| Base commit at the start of this session | `c54a8c7c` — the 2.2.3 release line, after the fan-out lifetime fix |
| Product | PS4flix (package token `GMCACinema`, title ID `GMCX00000`, data `/data/GMCACinema`) |
| Version in `CMakeLists.txt` | `2.2.4` |
| Recovered baseline | `0760175`, tree `5d24ab8654dbd030f6e1b673d1a86610acbc3695`. All five original commits imported by fast-forward. |
| Release | [`cinema-v2.2.3`](https://github.com/kidseib/gamepad-media-center-aggregator/releases/tag/cinema-v2.2.3) at `5145f508`. Published bytes verified. |

## 2.2.4 — playback routing is source-qualified (logic-tested and CI-built)

Mission priority 1: "playback routing collisions between servers sharing relative paths. Use
source-qualified identities." Routes were keyed by the file path alone, so two authorized servers
with the same layout (the same NAS mount, a mirror) overwrote each other and playback could ask
the wrong server for a path it does not serve (401/404, or another server's file).

- `app/include/api/aggregate/route_table.hpp` (new): routes keyed by **(path, source)**; the
  clicked row's source wins; unique paths still route without a hint; an ambiguous path never
  resolves to a different server; the same (path, source) refreshes in place.
- `aggregated_backend.cpp`: `rememberRoute`/`resolvePlayback`/`downloadUrl`/`authHeadersFor`
  use it and log ambiguous paths instead of using the server recorded last.
- `tests/test_playback_route.cpp` (new): 34 checks; whole L0 suite 47/47.
- Downloads and their credentials are source-qualified as well (`sourceOf` + `downloadUrlFor`),
  and an id with no source plays from the first source that actually serves the path.

Named runs checked first: `cinema-ps4` [46772449573](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449573)
(`build-ps4` success, `release` skipped); `ui-capture` [46772449555](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449555)
(happy/hang/slow success; `unavailable` stuck in `Install desktop dependencies` — a stuck runner
step to rerun, not a product failure).

**Code at the routing step:** `e8fde4de` — "Fix the download worker build and route fallback keys" (pushed to
`ps4flix-freebuff` and fast-forwarded into `cinema-development`).
**CI evidence on that commit:** `cinema-ps4` run
[46777122571](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46777122571)
succeeded — `build-ps4` built and uploaded artifact `PS4flix-PS4-34` (66,662,811 bytes, artifact
SHA-256 `a1726663…e416b`; `release` skipped, as a branch push has no tag) — and `ui-capture` run
[46777122443](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46777122443)
succeeded on **all four** scenarios: happy, slow, hang and unavailable. (The build of `f62ec12d` had
failed: the download worker lambda did not capture `item`; the fix is what turned CI green.)
**Next action after SRC-01:** SRC-02 — the per-source filter polish (AGG-07); then SRC-04 (say
when only one source is contributing, and why). Source-keyed ids and routes are done.
**Limitations:** CI-built and desktop-captured, **not console-verified**; the route rules are
logic-tested (36 checks), the integrated playback/download path has no automated UI test.
**Open CI note:** `ui-capture` run 46772449555's `unavailable` job was stuck in `Install desktop
dependencies` and blocked its own rerun; the newer runs above supersede it.
**Not done:** no local `.pkg` build (CI built and uploaded one) and no console verification; the
Sources desktop capture is the only screenshot evidence for this increment.

## 2.2.4 — the Sources screen (CI-built, desktop-captured, not console-verified)

SRC-01 is implemented on top of the source-qualified routing: Settings → **Sources** lists every
configured source with a provider badge, its name, live state (connected / error / disabled /
checking), library count and a plain-language failure reason, probed from that source's own
`/library/sections`. Controller controls: **A** grab + D-pad move (saved order is the routing
preference), **Y** on/off, **X** retries a row in error (healthy rows have no check action), **LB**
refreshes all, **B** back. Enable/disable persists in `cinema_disabled_sources` and excludes the source from
`buildUnifiedSources` and from playback/download resolution (backend rebuilt on change); the order
persists in `cinema_source_servers`. The last source that can answer cannot be switched off, and an
all-off configuration falls back instead of building an empty aggregate. The Sources row is in
Settings for every provider, including a single-server setup.

- Policy + tests: `app/include/api/aggregate/order.hpp` (`sourcePin`, `arrangeSources`,
  `chooseSources`), `AppConfig::sourceServerOrder()/setSourceServerOrder()`, disabled exclusion in
  `buildUnifiedSources`, empty-`Fanout` completion. `tests/test_source_arrangement.cpp` (15 checks)
  and an empty-fanout case; whole L0 suite **49/49** locally.
- Status: `app/include/api/source_status.hpp`, `app/src/api/source_status.cpp` (generation-guarded
  probes, `providerLabel`, `plainReason`). Screen: `app/include/view/sources_manager.hpp`,
  `app/src/view/sources_manager.cpp`; Settings row `setting/sources`; `main.setting.sources` in all
  14 locale files.
- **Source-keyed identity:** `api/aggregate/identity.hpp` encodes `agg:s<source-id>:<native>`;
  old numeric ids decode through `cinema_source_id_baseline`, frozen when the format first ran, so
  a reorder cannot retarget a saved offline-cache entry, download or watchlist row. A switched-off
  source's ids resolve to nothing: detail/grid pages and playback say so, `downloadUrlFor` and
  `authHeadersFor` return empty. `tests/test_aggregate_identity.cpp` (47 checks: legacy decode,
  live disable through the real chooser, and reorder identity).
- **Live library reload:** `AppConfig::sourcesChanged` fires on enable/disable, reorder and
  `removeServer`; `HomeTab`, `MediaCollection` and `SearchTab` subscribe and reload, so rows leave
  an open merged library immediately. Retry is the X action only on failed rows.
- Build evidence on **code HEAD `eb3d73cb`** (pushed to `ps4flix-freebuff`, fast-forwarded into
  `cinema-development`): `cinema-ps4` run
  [46801040241](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46801040241)
  succeeded (`build-ps4` built the package and uploaded artifact `PS4flix-PS4-45`, 66,793,928 bytes,
  SHA-256 `a1fee7a8…f83386`; `release` skipped — branch push, no tag); `ui-capture` run
  [46801040318](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46801040318)
  succeeded on all five scenarios, including the new `sources` job. That job uploaded
  `PS4flix-desktop-sources-31` (287,769 bytes, SHA-256 `3a728192…741e8`): `03-sources.png` shows the
  Sources screen with Mock Jellyfin and Second Server both **Connected / ON**, two libraries each,
  `2 of 2 sources active`, and A Move / Y On-Off / LB Refresh all / B Back hints. The same log has
  `sources: rendered 2 row(s) (Mock Jellyfin + Second Server)` and
  `config: froze source id baseline with 2 source(s)`. Earlier SRC-01 commits: `cf3a48b0` was
  green on both workflows (cinema-ps4 46787599964, ui-capture 46787599980); `205f344b` built and
  passed `cinema-ps4` 46794335472, while its new `sources` job failed only its evidence grep
  before the route and rendered-row log were fixed.
- **Limitations:** not console-verified. The capture runs two local mock Jellyfin servers, not a
  real household library, and cannot exercise a physically disconnected server or a real controller.
  The screen's strings are English-only. Old numeric ids decode through the order frozen on the
  first run of the source-keyed format; an id written after a reorder by a pre-upgrade build cannot
  be told apart historically, so it decodes through that frozen order rather than an unknowable
  older one.
- **Next action:** SRC-02 (remaining) — per-source filtering and the preferred-order/filter UI
  polish (AGG-07); then SRC-04 ("only one source is contributing, and why").

## What this session set out to do

The mission's first item: the `hang` scenario of the desktop UI capture job failed (run
`46626227832`), the mission asked for the actual cause, and no console verification exists for
`01a5d10`.

## Root cause of the failing `hang` scenario (evidence, not a guess)

Read from the run's own artifacts (`/tmp/backtrace.txt`, `app-log.txt`, `mock-jellyfin.log`, the
captured PNGs) — not inferred:

1. **The scenario could never test what it claimed.** `AppConfig::backend()` builds an
   `AggregatedBackend` only when **more than one** source is configured. The `hang` job seeded a
   single source, so the run took the plain `JellyfinBackend` path and **no `aggregate:` line could
   exist**. The assertion `grep -E "watchdog fired|aggregate: .*deadline"` was therefore
   unsatisfiable by construction.
2. **The app was not hung.** `01-home-after-deadline.png` shows a real error dialog plus the
   diagnostics line `Home · error: Timeout was reached`; `04-movies-after-deadline.png` shows
   `Unable to load / Timeout was reached` with `Movies · error after 3.29 s`. Every request hit the
   3 s HTTP budget (`HTTP::TIMEOUT`), so both loaders terminated — just not through the watchdog.
   The `bt` backtrace at +11 s shows the main thread inside `Application::frame()` (rendering), not
   blocked on a socket.
3. **Real product defect found while tracing it.** `JellyfinBackend::getHomeHubs` built Next Up,
   then Views, then one "Recently Added" request per library **inside a single try block**. One
   library timing out threw away every hub already built — including Next Up, which had answered.
   One slow library emptied Home instead of degrading it. That is the "partial results must render"
   requirement failing in the most visible screen of the product.
4. **Real diagnostics defect.** `HomeTab`'s error callback logged nothing at all, so the app log had
   no line saying Home had failed; a captured run could not distinguish "no source answered" from
   "the callback was lost". `MediaCollection`'s error path had the same gap (on-screen line only).

## Changes made (this session)

### Code

| File | Change |
|---|---|
| `app/include/api/aggregate/fanout.hpp` (new) | The one-shot fan-out completion counter extracted from `aggregated_backend.cpp`, now header-only and free of borealis, so its lifetime rules are testable. Each `slot()` fires at most once; the deadline thread holds a strong reference; `done` runs exactly once. |
| `app/src/api/aggregate/aggregated_backend.cpp` | Uses the shared `Fanout`; one `reportFanout()` place emits the completion and deadline lines; `getContinueWatching` now counts failed sources (it used to swallow them silently); the combined grid reports `aggregate: grid rendered N row(s) … F failed` and remembers which sources failed. |
| `app/include/api/aggregate/aggregated_backend.hpp` | `Fanout` is an alias of the shared type; `GridCache` remembers per-source failure. |
| `app/src/api/jellyfin/backend.cpp` | `getHomeHubs` tolerates a failing Next Up / Views / per-library request: it keeps the rows that arrived, logs `home: N hub row(s), M library request(s) failed`, and only reports an error when nothing at all could be produced. |
| `app/src/tab/home_tab.cpp` | The Home error path now logs `home: failed after N ms: <error> (sources: …)` — the counterpart of the existing success line. |
| `app/src/tab/media_collection.cpp` | Grid page failures log `MediaCollection <id>: page N failed after X s: <error>`. |
| `tests/test_aggregate_fanout.cpp` (new) | 29 L0 checks: all-answered, deadline, late child, owner-gone (the actual regression), no-deadline, duplicate tick. |

### Test harness (the invalid assumption, fixed without weakening assertions)

| File | Change |
|---|---|
| `.github/workflows/ui-capture.yml` | `hang` now runs **two** sources: `:8096` stalls every `/Items` request, `:8097` answers normally. Assertions changed from "some watchdog message appeared" to the product invariants: partial Home rows from the answering source, the stalled library named, the grid rendered, the stalled source named on the grid, and the app still alive at the end. `happy`/`slow` now match the exact success line instead of any line containing `hub row`. |
| `scripts/ui-audit/seed-config.sh` | Accepts a fourth argument: a second **reachable** source (the dead one is the third), so a scenario can configure two live servers. |
| `scripts/ui-audit/run_desktop.py` | A finished route leaves the app running, as every scenario's last line already claimed; CI's gdb step can now attach to a live process instead of reporting "app not running". |

## Verification actually run here

- **logic-tested:** all **45** `tests/test_*.cpp` compile and pass on Linux with `g++` 14
  (`-Iapp/include -Ilibrary/borealis/library/include/borealis/extern`; `tests/run.sh` is
  macOS-flavoured and was not used). Includes the new `test_aggregate_fanout` (29 checks).
- **syntax-checked:** `aggregated_backend.cpp`, `jellyfin/backend.cpp`, `home_tab.cpp`,
  `media_collection.cpp` parse with `g++ -fsyntax-only` against the real borealis headers
  (`-DBRLS_RESOURCES="/tmp"`, vendored fmt/tweeny/yoga/nanovg/nlohmann, stubbed `curl/system.h`).
- **Not run here:** no desktop build (this container has no cmake, SDL or libmpv), no screenshots,
  no PS4 package, no console. Those are CI's job and the next sections record them once they exist.

## Known limitations carried forward

- The aggregate deadline (8 s) is a net for a *lost callback*, not for slowness: any HTTP request
  gives up at 3 s (`HTTP::TIMEOUT`), so a merely slow server can never reach it. The `hang`
  scenario therefore proves partial rendering and attribution, not the deadline; the deadline is
  covered by `tests/test_aggregate_fanout.cpp` instead.
- The on-screen diagnostics line is a single sticky line, not the persistent multi-provider panel
  the mission asks for (SRC-03 remains open; SRC-01's source screen shipped in 2.2.4).
- Nothing here is console-verified. A physical PS4 is not attached to this environment.

## Second increment (same session): the parental-control choke point

`app/include/cinema/profile_policy.hpp` + `tests/test_profile_policy.cpp` (58 checks) +
`AggregatedBackend::applyPolicy`/`applyPolicyToHubs` wired into Home, Continue Watching, the merged
grid and search. Fail-closed on unknown ratings; adult profiles are not age-gated; the default
policy is unrestricted, so merged output is unchanged until a restricted profile is installed.
**logic-tested and syntax-checked only** — the profile selector, PIN screen and profile storage are
not built.

## Delivery bundle (because the push is blocked)

`../ps4flix-2.2.3-delivery/` — `0001-*.patch` (apply with `git am`), `changed-files.txt`,
`ps4flix-2.2.3-source.zip`, `SHA256SUMS.txt`. Regenerate after any further commit.

## Third increment (same session): access checks + a release job that could not run

- Every route that can show a title now consults the policy: a source's own grid and section rows,
  episodes (both paths), My List (both paths), details (deep links), and playback (throws).
  `gated()`/`gatedHubs()` are identity functions when unrestricted, so default behaviour is intact.
- `cinema-ps4.yml`'s `release` job fixed: unset `${version}` (fatal under `set -u`), a three-asset
  assertion while only two are staged, `prerelease: contains(ref_name,'-')` true for every tag, and
  the release title. The rewritten shell was executed locally: notes step exits 0 and names
  `PS4flix-PS4-2.2.3.pkg`; the asset check passes for one package, fails for two or a missing sums file.

## Verification at the 2.2.3 recovery checkpoint

| Check | Result |
|---|---|
| L0 tests (`tests/test_*.cpp`) | **46/46** pass at that checkpoint |
| Type-check sweep, all 106 `app/src` sources | 85 pass; 21 blocked only by `mpv/client.h`, `curl/curl.h`, `libtorrent` (absent here). Zero code errors |
| Workflow YAML parse | `ui-capture.yml`, `cinema-ps4.yml` parse |
| `bash -n seed-config.sh`, `py_compile run_desktop.py` | ok |
| Release-job shell, executed locally | notes step exit 0; asset check pass/fail as intended |
| Clean-room replay (fresh clone + `git am` + tests) | 46/46, tree hash identical |

**At that checkpoint:** no CI run, no `.pkg`, no screenshots, no console verification. The 2.2.4
runs and the Sources capture listed above supersede those limitations.

## Recovery continuation

The bundle and patch SHA-256 fingerprints are
`91d4140dc29c9ae6e1c0c8cf0dd373239e6ee648d89638d55deaf183244de95a` and
`4049b019528231700994f0753c631fd86460ed463269bc9e1f22e042caeed254`, respectively.
GitHub accepted a fast-forward dry run. Package staging now uses its declared version and rejects
multiple packages. The UI harness checks liveness before cleanup and requires a positive count of
failed library requests in the hanging scenario.

## Original recovery instructions

0. A maintainer with write scope pushes `cinema-development`; then watch `ui-capture` (all four
   jobs) and `cinema-ps4`.
1. Push this increment and watch `ui-capture` (all four jobs) and `cinema-ps4`.
2. If `hang` still fails, read the *new* log lines first: `home: N hub row(s), M library request(s)
   failed`, `aggregate: Home rendered …`, `aggregate: grid rendered …`.
3. Then continue with SRC-01/SRC-03 (Sources screen, provider attribution) — the next user-facing
   milestone.

## Browsing worker contention

Borealis processes `brls::async` tasks on one worker. A stalled Jellyfin Resume request and
two sequential library timeouts can occupy that worker for nine seconds before a healthy
provider runs. That exceeds the aggregate Home deadline. Jellyfin Home, section enumeration,
grid pages and individual hubs now use the existing parallel HTTP pool. Each Home provider has
a seven-second budget shared by its sequential requests. The modified source passed syntax
checking with Borealis and system libcurl headers. Native and desktop verification are pending.


## Release validation and follow-up

- Native PS4 run [46769210833](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46769210833)
  passed. Its 67,239,936-byte PS4 PKG checksum and embedded PARAM.SFO identity were verified.
  Title is `PS4flix`; title ID is `GMCX00000`.
- Desktop run [46769210843](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46769210843)
  passed happy, slow, hang and unavailable. Inspected all 27 frames and app logs. Home completed
  in 0.24 s, 4.82 s, 6.02 s and 0.23 s, respectively. Hang recovered eight Movies and four Shows
  while one source timed out. The earlier serialized run reached its 8 s Home deadline without
  collecting any hubs. These are Linux mock-server measurements.
- JoPlay's published PS4 showcase shows artwork-led lanes and direct See All navigation.
  It provides an interaction reference. A controlled PS4 timing comparison is still open.
  [JoPlay showcase](https://github.com/JVK3R/JoPlay).
- Follow-up changes after the release tag invalidate stale Home and Movies/Shows responses after
  refresh, stop duplicate grid requests within a load, and hide the Home spinner when Continue
  Watching is usable. Syntax-checked the two translation units. Fixed the capture fixture's
  repeated pages and replaced its single red pixel with deterministic 2:3 artwork. Locally
  verified end-of-list and image decoding. CI checks the integration.
- Next: verify the tagged release bytes, inspect the follow-up captures, then measure
  time to first row and controller focus stability in the progressive Home follow-up.
  Physical PS4 acceptance and a controlled JoPlay timing comparison remain open.

## Progressive unified Home

After the 2.2.3 tag, the aggregate backend can send the first eligible provider's Home hubs
before the terminal fan-out. Home displays the rows without its loading overlay. The final merge
uses the existing provider order and replaces provisional rows. If focus was in a provisional
row, Home restores it to the corresponding final row when available. Both deliveries enforce
the profile policy. Backend lifetime checks also cover browse callbacks queued during a source
switch. The two changed source files passed syntax checking against the checked-out headers.
The hanging-source desktop scenario now requires positive provisional rows earlier than the
terminal merge. Per-library streaming within a single provider and progressive grid paging
still need design and runtime coverage.


## Published 2.2.3 and source attribution

Tag workflow [46770482632](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46770482632)
completed both native compilation and publication. Downloaded both assets from the release.
`PS4flix-PS4-2.2.3.pkg` matched `SHA256SUMS.txt` and the GitHub digest:
`061c56c2f3e903e34e8ab8cac7499998a2a5138bbc192e4315cd5882be09444f`.
The embedded title is PS4flix, the title ID is `GMCX00000`, and the embedded icon matches
the tracked PS4flix artwork. This build is not console-verified.

Development then added explicit configured server labels to the multi-version playback picker,
including the preferred version, without changing which stream plays. The focused aggregate
merge and version-label tests cover preservation of quality and source names. The Sources screen
shipped in 2.2.4; per-source filtering and the preference/filter UI remain open. Confirm the
preferred and alternate servers with two separately named authorized libraries before moving on
to the next roadmap item.


The progressive Home capture from run 46771195381 showed three provisional hubs at 234 ms and
the final merge at 6,026 ms. The screenshots exposed a regression where a provisional poster
from the healthy provider could disappear when the merged row selected the stalled provider's
preferred artwork. Final Home cards now retain an already-cached provisional poster for the
same conservatively matched title when the preferred poster is absent from the texture cache.
This changes only the displayed card artwork. The capture now asserts the cached fallback.


## Handoff at session close

- Repo `kidseib/gamepad-media-center-aggregator`, branch `cinema-development`. The latest code
  commit is `eb3d73cb6a9b153f1dfc4c57b1a18854be47dcc4`; only documentation follows it. No
  uncommitted code remains.
- Recovered all five original commits through `0760175`. The recovered tree is
  `5d24ab8654dbd030f6e1b673d1a86610acbc3695`. The verified release uses `5145f508`.
  `torrent-engine` remains at `ab0618fe8c88d7de969f1ed849c3add0fa7fdfdc`.
- [Download PS4flix 2.2.3](https://github.com/kidseib/gamepad-media-center-aggregator/releases/tag/cinema-v2.2.3).
  The release contains exactly `PS4flix-PS4-2.2.3.pkg` and `SHA256SUMS.txt`. Both were downloaded
  and verified. Package title is PS4flix and title ID is GMCX00000. Console verification remains open.
- The development branch includes cancellation guards, progressive Home, synthetic capture
  artwork, and configured server names in the version picker. The artwork fix retains valid
  cached posters across the final merge. Its latest validation status is below.

- Published tag native build and release, success. [Run 46770482632](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46770482632)
- Release-candidate desktop happy, slow, hang, unavailable, success. [Run 46769210843](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46769210843)
- Progressive Home desktop validation, success. [Run 46771195381](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46771195381)
- Provider attribution branch native build, success. [Run 46771710809](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46771710809)
- Latest development artwork fix native build, in progress. [Run 46772449573](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449573)
- Latest development artwork fix desktop validation, in progress. [Run 46772449555](https://github.com/kidseib/gamepad-media-center-aggregator/actions/runs/46772449555)

### Resume here

1. Check the latest two development runs above. Open the hang artifact and confirm the log
   reports provisional Home rows before the final merge and retained cached posters afterward.
   Compare the boot and final Home frames. Read job logs before retrying a failure.
2. On a physical PS4, install the published package and test Home, Movies, Shows and playback
   with one responsive and one stalled authorized source. Record first row, final merge, focus,
   and whether playback and settings persistence work. Use the same console and library data
   for a controlled JoPlay timing comparison.
3. Continue SRC-02/SRC-03/SRC-04. Source-keyed `agg:` ids and the source-keyed routes are done;
   next is the per-source filter polish (AGG-07), then SRC-04 (say when only one source is
   contributing, and why). Test with two same-provider servers that reuse a relative media path.
   Keep the release tag fixed.
