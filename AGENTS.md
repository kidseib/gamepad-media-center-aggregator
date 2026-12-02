# GMCA Cinema — working notes

GMCA Cinema is a **standalone PS4 media application** built from
[GMCA](https://github.com/thcolin/gamepad-media-center-aggregator) (Apache-2.0, itself pleNx ←
Switchfin). It adds a unified multi-provider library, a Cinema browsing layout, its own product identity,
and a Netflix-inspired television presentation — **without removing any GMCA capability**.

This file is the contract for anyone (human or agent) working in this fork. Read it before
changing code; it is kept current with every milestone.

## Permanent product requirements

Cinema is a unified entertainment center, not simply a skin or a multi-provider switcher. Unified browsing is mandatory, not an optional later experiment. In Cinema mode all enabled authorized Jellyfin (including multiple servers), Stremio, Plex and Emby connections should be available concurrently in Home, Movies, Shows, global search and Continue Watching. Keep Stremio account login and automatic add-on synchronization; manual manifest entry is not an acceptable replacement. Preserve provider-specific browsing and Classic mode. Merge matching media only through reliable identifiers and conservative mappings, retaining distinct episodes, playback options and provider state.

Deliver a polished original cinematic TV interface with hero artwork, horizontal carousels, continuous vertical category browsing, rich details, seasons/episodes, configurable appearance and responsive controller navigation. Add authorized IPTV playlists and Live TV as a planned milestone. Add Kids & Family and restricted profiles with PIN protection, fail-closed unknown ratings, approved sources and restriction enforcement throughout browsing, search and playback. A family category alone is not access control.

Use asynchronous independent provider loading, pagination, bounded caches, request cancellation and recoverable errors; one unreachable source must never freeze the entire application. Do not copy proprietary UI assets or log secrets. Follow ROADMAP and BACKLOG; update them with evidence each iteration. Keep PS4 CI artifacts and tagged releases distinct; a green build is not proof of physical-console functionality.

## Permanent goal (approved 2026-12-01)

Cinema is a **household entertainment hub**, not a redesigned GMCA and not a provider switcher.
The permanent scope, in the order it is built:

1. **Unified library** across Jellyfin (several servers), Emby, Plex and Stremio: simultaneous
   connections, add-on sync, conservative dedupe, combined episode availability, universal search,
   preferred sources, manual playback selection.
2. **Cinema interface**: hero, carousels, continuous vertical browsing, rich details, controller
   navigation, focus restoration; Classic mode, themes and accents preserved.
3. **Profiles and parental control**: several household profiles with independent history,
   favourites, recommendations, Continue Watching, appearance and source permissions; Kids profiles
   with age limits, approved libraries/channels/groups, unknown ratings blocked, PIN on adult
   profiles and settings, enforced on every browsing/search/recommendation/playback route.
4. **Live TV / IPTV**: several M3U/M3U8 sources, combined channel libraries, EPG, favourites.
5. **YouTube**: search, channels, subscriptions, playlists, playback — native integration, where
   technically supported.
6. **Twitch**: live streams, browsing, search, followed channels, playback — feasibility-gated.

Sequencing is fixed by dependency, not preference: **profiles before IPTV** (approved), so every
new source type is born behind the permission gate instead of retrofitted. A new source type must
never be able to bypass the rating/source policy, and must never merge into movie/series identity:
IPTV channels, YouTube videos and Twitch streams keep their own ids and their own sections.
No unrelated scope expansion: work that is not on this list waits.

## Licence boundary (non-negotiable)

Cinema is Apache-2.0 and stays Apache-2.0. Third-party code is reused only in ways that keep that
true:

- **GPL-3.0 (or any copyleft) code is never linked into Cinema.** Playtube/Playtube Kids is GPL-3.0:
  it may be a separate package Cinema hands off to, or its *approach* may be reimplemented, but its
  source is not copied into this tree. See `docs/PROVIDERS.md`.
- Every external integration records its licence and its decision **before** the integration code
  lands, and never relabels someone else's work as ours.
- No dependency without a stated reason, a licence check and an entry in the changelog.

## Verification vocabulary (use these words exactly)

| Word | Means | Does not mean |
|---|---|---|
| **logic-tested** | an L0 test ran and passed here | anything about UI, network or console |
| **syntax-checked** | the file parsed against real headers | that it compiles or links |
| **CI-built** | a green workflow run produced the package | that anyone installed it |
| **packaged** | a `.pkg` + `SHA256SUMS.txt` exist | that it launches |
| **published** | a `cinema-v*` tag has a GitHub release carrying its assets | that it was tested |
| **console-verified** | a human ran it on hardware and reported | — |

"Built by CI" is not "runs on a PS4". A green artifact is not a release. An unreleased commit is
not a shipped feature.

## Product identity (never change casually)

| Thing | Value | Why it matters |
|---|---|---|
| CMake project / package name | `GMCACinema` | Names the binary, the `/data` folder, the IPC socket, the config dir |
| PS4 title ID | `GMCX00000` | A different title from GMCA's `GMCA00000`: the console installs them side by side |
| PS4 update-helper title | `GMCU00001` | Distinct helper under `/system/vsh/app/`, so the two apps' updaters can't collide |
| PS4 data folder | `/data/GMCACinema` (`GMCA_PS4_DATA_DIR`) | Config, downloads, torrent state, update staging — fully separate from GMCA |
| PS4 home-screen name | `PS4flix` (since 2.2.0; was `GMCA Cinema`) | `PS4_PKG_NAME` |
| In-app display name | `PS4flix` | `AppVersion::getDisplayName()` / `BUILD_DISPLAY_NAME` — UI only; never paths, sockets or client ids |
| Release tags | `cinema-v*` | **Only** these are Cinema releases; GMCA publishes `v*` |
| Update channel | `release_channel::isCinemaTag` + `kidseib/...` releases | Guarantees an upstream GMCA package is never offered or installed |

Anything that changes one of these must update `docs/RELEASING-CINEMA.md` and the table above in
the same commit, and say in the commit body why.

## Branches

- `cinema-development` — the Cinema line. All Cinema work lands here.
- `torrent-engine` — the untouched base this fork started from (GMCA + torrent streaming).
  **Never rewrite, rebase or push to it.** Upstream syncs are deliberate merges, never
  automatic: `git merge upstream/dev` reviewed by hand, and only after the CI is green.
- Upstream remotes are read-only references. Nothing in this fork auto-merges them.

## Layout of the code

```
app/src/{activity,api,client,tab,torrent,utils,view}   application code
app/include/…                                          headers, mirrors the above
app/platform/{ps4,vita,switch,win32,osx,android}       per-platform glue (PS4: updater, sce_sys)
resources/xml/…                                        borealis layouts (inflated at runtime)
resources/i18n/<lang>/main.json                        14 languages, kept in parity
library/borealis                                       submodule + scripts/patches/borealis-fixes.patch
tests/test_*.cpp                                       standalone logic tests (no CMake)
tests/run.sh                                           full suite on Linux; macOS needs ELF objcopy (see below)
```

The UI is borealis: XML layouts + C++ views, `RecyclingGrid`/`RecyclingVideo` for virtualized
content, `media::Backend` for provider access, `AppConfig` (singleton, JSON) for settings.

## Build and verify

PS4 (the deliverable — needs the pacbrew container, this is what CI runs):

```sh
# inside xfangfang/pacbrew:250221, deps from the ci-deps releases (see the workflow)
cmake -B build -DPLATFORM_PS4=ON -DVERSION_BUILD=<n>
make -C build -j$(nproc)          # -> build/*.pkg
```

Desktop (fast iteration, **not** a substitute for a PS4 package):

```sh
cmake -B build_desktop -G Ninja -DPLATFORM_DESKTOP=ON
cmake --build build_desktop
```

Logic tests (pure code, no Borealis):

```sh
./tests/run.sh                    # Linux: full 54-file suite (Darwin gets -arch,
                                  # but the provider file needs ELF objcopy)
g++ -std=gnu++17 -Iapp/include tests/test_cinema_channel.cpp -o /tmp/t && /tmp/t   # anywhere
```

`tests/test_aggregate_source_runtime.cpp` includes the real routing unit and uses the no-op stubs
in `tests/l0_stubs`; its injected provider-free children prove the aggregate gate itself.
`tests/test_provider_source_runtime.cpp` is the provider-boundary case: it compiles the real
`jellyfin::JellyfinBackend`, drives it through `AggregatedBackend`, and asserts its own signed
URLs/credentials for enabled sources versus no URL/headers for a disabled source. The runner
handles both special cases itself (the provider object's `.init_array` is stripped for that
standalone link; production keeps its normal initialization). Neither test is a network exchange
or console evidence.

`tests/test_grid_source_filter.cpp` pins the unified grid's source scope (stable id selection, the
filter inside the cache key, per-kind task selection) and the single-source notice's wording
without any UI dependency. Coverage is per source, not per library: two movie libraries on one
server are one contributing source.

Add a `tests/test_*.cpp` whenever the logic you write is pure (parsing, sorting, layout maths,
channel rules). UI behaviour is checked with the desktop harness (`scripts/ui-audit/`) and, on
console, by a human.

## Rules that keep this honest

- **Never report a check you did not run.** "Built by CI" ≠ "runs on a PS4". Say which one it is.
- **A screenshot is a desktop build's pixels.** Never present a mock-up as a screenshot, and never
  imply a console was used.
- **Never fabricate console results.** No physical PS4 is attached to the dev environment; say so.
- **Aggregation invariants (Alpha 2, `api/aggregate/`).** Merge a title only on provider ids that
  agree, or on an identical normalized title with both years known and within one; a conflicting id
  always vetoes. Never merge across kinds, seasons, specials or unknown episode numbers. Never
  overwrite the preferred source's fields — merging only fills gaps and appends playback rows. Any
  new source type must keep every provider's own rows and route follow-up calls by native id.
- **Preserve every working feature.** Plex/Jellyfin/Emby/Stremio, add-on sync, torrent streaming,
  subtitles, downloads, offline library, watch history, connection switcher, player options. A UI
  change that breaks one of them is a regression, not a trade-off.
- **No new dependencies** without a stated reason and a licence check.
- **Never log credentials or tokens.** `utils/log_redact.hpp` exists for this; use it.
- **XML attributes must exist** in the borealis class being inflated — an unknown attribute aborts
  the inflate at runtime (see the pitfalls list in `UI_REDESIGN.md`).
- Conventional Commits, English, scope = area (`cinema`, `ps4`, `updater`, `config`, `ui`…).
  One logical change per commit; the body says *why*.

## Docs map

| File | Content |
|---|---|
| `ROADMAP.md` | milestones and their real status |
| `docs/BACKLOG.md` | prioritised work, next first |
| `docs/TESTING.md` | what each verification level proves |
| `docs/AGGREGATION.md` | unified library: identity, merging, ordering, routing, known limits |
| `docs/RELEASING-CINEMA.md` | how a release is cut and checked |
| `CHANGELOG-CINEMA.md` | Cinema's own history (GMCA's `CHANGELOG.md` is kept as inherited) |
| `UI_REDESIGN.md` | GMCA's design system + verified borealis pitfalls (still accurate) |
| `DEVELOPMENT-JOURNAL.md` | the running log: what each iteration found, changed, tested and could not test |
| `docs/PROVIDERS.md` | every external integration: what it is, its licence, what we may reuse, its limits |
