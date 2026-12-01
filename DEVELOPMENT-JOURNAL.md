# GMCA Cinema — development journal

Running log, newest first. Purpose: a new session can resume from here without re-deriving what
was already learned. Every entry states what was **tested**, what was only **read**, and what was
**not possible** — the words are the ones defined in `AGENTS.md`.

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
