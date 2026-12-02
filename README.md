# PS4flix

**One home for your media. Built for the couch, designed for PS4.**

PS4flix (the product formerly documented here as GMCA Cinema — same title ID, same data folder, same
updater) is a free, open-source, standalone PS4 media center derived from [GMCA](https://github.com/thcolin/gamepad-media-center-aggregator) and its [PS4 torrent-engine fork](https://github.com/amansingh909/gamepad-media-center-aggregator). The goal is a polished, controller-first, Netflix-inspired experience that brings multiple authorized media sources together in a single application — without needing to switch active servers or manually reconfigure Stremio add-ons.

> **Development preview: 2.2.4-beta.4.** CI builds the PS4 package and desktop captures; physical-console compatibility and the new Cinema shell are not yet verified. IPTV and restricted profiles are planned, not shipped features.

[![PS4 build](https://github.com/kidseib/gamepad-media-center-aggregator/actions/workflows/cinema-ps4.yml/badge.svg?branch=cinema-development)](https://github.com/kidseib/gamepad-media-center-aggregator/actions/workflows/cinema-ps4.yml)

## Download and test

- [cinema-v2.2.4-beta.4](https://github.com/kidseib/gamepad-media-center-aggregator/releases/tag/cinema-v2.2.4-beta.4) — the current testing prerelease. It contains exactly one `PS4flix-PS4-2.2.4.pkg` and `SHA256SUMS.txt` (67,567,616 bytes; SHA-256 `dd772955c34df9b51814b4835ed8253ea2fecd0bb7234dc15980cf57c55864bc`).
- [All Cinema-tagged releases](https://github.com/kidseib/gamepad-media-center-aggregator/releases) — use `cinema-v*` releases only.
- [Development builds](https://github.com/kidseib/gamepad-media-center-aggregator/actions?query=branch%3Acinema-development).

Download the PKG and `SHA256SUMS.txt`, run `sha256sum -c SHA256SUMS.txt`, then install the PKG with Package Installer on a GoldHEN-enabled PS4. This is a CI-built, logic-tested prerelease: **it has not been installed or run on a physical PS4**, and firmware 14.02 is a testing target rather than a verified compatibility claim. Cinema is designed to install alongside original GMCA, using title ID `GMCX00000` and separate data under `/data/GMCACinema`.

## What we are building

| Area | Intended experience | Status |
| --- | --- | --- |
| Independent PS4 app | Separate title, settings and update channel | Built in CI; console test pending |
| Jellyfin | Sign into multiple servers; browse their libraries together | Unified multi-server browse shipped in 2.2.4 testing builds; console test pending |
| Stremio | Real account login and automatic installed add-on sync, not manual manifest entry | Existing backend inherited; regression testing pending |
| Plex and Emby | Keep existing connections, playback and provider-specific features | Existing backends inherited |
| Unified Home, Movies and Shows | All enabled sources visible simultaneously; optional source filters | Shipped in 2.2.4 testing builds; console test pending |
| Universal search | Search once across connected sources, merge matching titles and select an available playback source | Cross-source search shipped in 2.2.4 testing builds; console test pending |
| Cinema UI | Artwork-rich hero, horizontal carousels, continuous vertical browsing, rich details and episode pages | Planned |
| Continue Watching | Combined resume row with provider-aware progress and playback | Combined row shipped in testing builds; Cinema card treatment planned |
| Classic layout | Retain existing GMCA browsing as an alternative | Inherited layout; switch planned |
| Live TV / IPTV | Authorized M3U/M3U8 playlists, groups, channel logos, favorites and EPG where available | Planned |
| Kids & Family | Curated section and restricted profiles with PIN-protected adult access | Planned |
| Appearance | Dark, light, OLED black, customizable accents and accessible focus | Planned |

**Unified aggregation is not an optional cosmetic feature.** Cinema's default experience should eventually include all enabled sources at once, with independent browsing available when wanted. Individual servers and Stremio add-ons remain independently authenticated, configurable and removable.

## Design and quality goals

- A responsive TV-first interface with readable typography, predictable DualShock navigation, artwork-driven backgrounds, smooth focus and restoration of scroll position.
- Match titles using reliable metadata identifiers, preserve provider-specific availability and episode identity, and avoid merging unrelated titles.
- Keep playback, subtitles, downloads, offline libraries, watch history, connection management and existing supported stream types intact.
- Fetch providers and artwork asynchronously, cache within explicit memory budgets, and keep working when one source is slow, offline or misconfigured.
- Kids profiles must enforce content restrictions across search, recommendations, history and direct navigation; unknown ratings fail closed. A Kids category alone is not parental control.
- Support legitimate, authorized media sources. No paid content or third-party accounts are included with this application.

## Development and testing

The active project branch is [`cinema-development`](https://github.com/kidseib/gamepad-media-center-aggregator/tree/cinema-development). The original `torrent-engine` branch is retained as an untouched baseline. PS4 is the primary delivery platform; other inherited build targets are not promised Cinema releases.

- [Roadmap](ROADMAP.md) — milestones and acceptance criteria
- [Prioritized backlog](docs/BACKLOG.md)
- [Developer / agent instructions](AGENTS.md)
- [Testing standards](docs/TESTING.md)
- [Release process](docs/RELEASING-CINEMA.md)
- [Cinema changelog](CHANGELOG-CINEMA.md)

The Alpha 1 CI artifact proves compilation and packaging, not real-console playback or installation. Please report installation, launch, login, playback, settings persistence and coexistence with original GMCA, including firmware and relevant logs without credentials.

### Build from source

```sh
git clone --branch cinema-development --recurse-submodules https://github.com/kidseib/gamepad-media-center-aggregator.git
cd gamepad-media-center-aggregator
```

Use the pinned PS4 toolchain and dependencies in [cinema-ps4.yml](.github/workflows/cinema-ps4.yml). The implementation uses C++17, Borealis and MPV. See the upstream [architecture notes](MULTI_BACKEND.md) and [PS4 libtorrent notes](docs/ps4-libtorrent.md).

## Credits and license

GMCA Cinema is independent and is not affiliated with Netflix, Jellyfin, Stremio, Plex, Emby or the upstream maintainers. It uses original interface assets and does not copy commercial service branding. Distributed under the inherited Apache-2.0 license; see [LICENSE](LICENSE) and [NOTICE](NOTICE).

Credit to [thcolin / GMCA](https://github.com/thcolin/gamepad-media-center-aggregator), [amansingh909 / torrent-engine](https://github.com/amansingh909/gamepad-media-center-aggregator), pleNx, Switchfin and the homebrew community. The original project's documentation and inherited screenshots are available in the [untouched baseline branch](https://github.com/kidseib/gamepad-media-center-aggregator/tree/torrent-engine); they are not screenshots of Cinema's planned redesign.

## Acknowledgements

GMCA stands on the shoulders of the homebrew and open-source community:

- **[@dragonflylee](https://github.com/dragonflylee)** for [Switchfin](https://github.com/dragonflylee/switchfin), the Jellyfin client this is forked from
- **[@xfangfang](https://github.com/xfangfang)** for [wiliwili](https://github.com/xfangfang/wiliwili)
- [@natinusala](https://github.com/natinusala) and XITRIX for [borealis](https://github.com/natinusala/borealis)
- [@devkitPro](https://github.com/devkitPro) and switchbrew for [libnx](https://github.com/switchbrew/libnx)
- [@proconsule](https://github.com/proconsule) for [nxmp](https://github.com/proconsule/nxmp)
- [@averne](https://github.com/averne) for the [FFmpeg](https://github.com/averne/FFmpeg) hwaccel backend and the deko3d backend of mpv
