# Testing standards

Every claim in a commit, changelog or release note must map to one of the levels below. Say which
one you used. Levels are not interchangeable.

## L0 — Logic tests (fast, no device)

`tests/test_*.cpp`, compiled standalone by g++ with `-Iapp/include` (no Borealis, no GPU, no
network). Used for parsing, sorting, layout maths, channel rules, state machines.

```sh
g++ -std=gnu++17 -Wall -Iapp/include tests/test_cinema_channel.cpp -o /tmp/t && /tmp/t
```

`tests/run.sh` runs the full suite on Linux; it adds `-arch` only on Darwin. It has two
special cases. `tests/test_aggregate_source_runtime.cpp` includes the real routing unit, uses the
no-op Borealis/curl stubs in `tests/l0_stubs`, and links without the browsing half of
`AggregatedBackend` (`-Wl,--unresolved-symbols=ignore-all` on Linux); its injected provider-free
children prove the aggregate routing gate itself. `tests/test_provider_source_runtime.cpp`
compiles the real `jellyfin::JellyfinBackend` into a separate object, strips that object's global
init array for this standalone link, and drives the real provider's `downloadUrl()`/
`authHeaders()`/direct-play `resolvePlayback()` through `AggregatedBackend`: a disabled source
must yield no URL or credentials, while an enabled source returns its own signed URL and
MediaBrowser header. That object-stripping step needs `objcopy`/`llvm-objcopy` (ELF). On a host
without either, the runner prints a `SKIP` line and returns failure for that required file rather
than claiming a pass; use Linux for the full 53-file suite. The disabled-source assertions cover
`resolvePlayback` and the source-qualified `downloadUrlFor`/`authHeadersFor(path, child)` that the
download queue uses. The older one-argument `downloadUrl(path)`/`authHeadersFor(path)` are legacy
preferred-source helpers when no route is recorded and are not claimed as a disabled-source gate.
Neither test is a provider/HTTP network exchange. Run the whole suite with:

```sh
./tests/run.sh
```

**Proves:** the pure logic behaves as asserted. **Does not prove:** anything about the UI.

### Aggregation (Alpha 2)

`tests/test_aggregate_match.cpp` and `tests/test_aggregate_merge.cpp` cover the unified library's
pure logic: provider-id extraction, title normalization, the conservative match/veto rules, episode
slot matching, merging (preferred source keeps its fields, every source's files appended once) and
source ordering.

```sh
g++ -std=gnu++17 -Wall -Iapp/include -Ilibrary/borealis/library/include/borealis/extern \
    tests/test_aggregate_match.cpp -o /tmp/tam && /tmp/tam
g++ -std=gnu++17 -Wall -Iapp/include -Ilibrary/borealis/library/include/borealis/extern \
    tests/test_aggregate_merge.cpp -o /tmp/tam2 && /tmp/tam2
```

A `-fsyntax-only` pass with stubbed third-party headers (`curl`, `fmt`, `nanovg`, `tweeny`) is a
cheap way to catch typos in the API/aggregation sources on a machine without libmpv/SDL: it is
**not** L1 and never proves a build.

## L1 — Compile (the gate)

`cmake -B build -DPLATFORM_PS4=ON && make` in the pacbrew container is Cinema's authoritative
compile. `PLATFORM_DESKTOP=ON` is a useful, faster variant that catches most C++ errors; it is not
a PS4 build.

**Proves:** the code compiles and links for the target. **Does not prove:** it runs.

## L2 — Package (the deliverable)

The CI produces `GMCA-Cinema-PS4-<version>.pkg` and `SHA256SUMS.txt`. A package existing proves
the toolchain, the identity strings and the resources all lined up.

**Proves:** an installable artefact exists and is reproducible from the tag.
**Does not prove:** that it installs cleanly, launches, or plays video.

## L3 — Desktop run (pixels and interaction)

Running the desktop build (`PLATFORM_DESKTOP=ON`) is how layout, spacing, typography, focus order
and animations get reviewed. Screenshots **must** come from a real run of that build.

- Say plainly that a screenshot is a desktop build.
- Never present a mock-up, a design sketch or a generated image as a screenshot.
- Desktop behaviour (mouse, windowed GL, no memory ceiling) is not console behaviour.

**Proves:** the layout renders and responds as a desktop app. **Does not prove:** PS4 frame
rate, memory headroom, controller feel or decoder behaviour.

## L4 — Physical PS4 (the only console evidence)

Install the package on a GoldHEN 14.02 console, then check: installation beside GMCA, launch,
navigation, playback (direct play and transcode), subtitles, downloads, torrent streaming,
offline mode, connection switching, and the layout/theme settings.

This environment has **no console attached**. L4 is a human report, not something an agent can
produce. Never write "verified on PS4" without a report that says so.

## What to run for a change

| Change | Minimum |
|---|---|
| Pure logic / parsing / settings keys | L0 test + L1 |
| UI layout, theme, text | L1 + L2 + L3 (screenshot) |
| Playback, torrent, downloads, auth | L1 + L2, then L4 before it is called working |
| Identity, packaging, updater | L1 + L2 + release-asset check + L4 when possible |

## Release-blocking failures

- A crash or hang on launch, tab switch, details open/close, or playback start.
- A settings, download or login regression versus the previous Cinema release.
- Credentials, tokens or full private URLs printed in logs or shown on screen.
- Any change that makes Cinema installable over GMCA, or makes a GMCA package installable over
  Cinema.
