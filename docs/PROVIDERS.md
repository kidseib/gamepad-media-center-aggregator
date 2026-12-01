# External providers — licence and feasibility

Every source Cinema browses or plays from is recorded here **before** integration code lands:
what it is, how it is reached, what may be reused, and what it cannot do. This file exists because
"no new dependencies without a stated reason and a licence check" needs somewhere to point.

## In-tree sources (already implemented)

| Source | Protocol | Licence position |
|---|---|---|
| Jellyfin / Emby | REST, `api/jellyfin/` | first-party code, Apache-2.0 |
| Plex | REST + plex.tv auth, `api/plex/` | first-party code, Apache-2.0 |
| Stremio | add-on HTTP protocol, `api/stremio/` | first-party code, Apache-2.0 |
| Torrent streaming | libtorrent (inherited from GMCA, pinned in CI) | inherited dependency, unchanged |
| Local / remote files | POSIX + HTTP, `client/` | first-party code |

## Live TV / IPTV (planned, M5)

- Reached over plain HTTP: extended M3U/M3U8 playlists and XMLTV guides. No third-party library is
  needed; parsing is first-party and unit-tested (L0).
- Only playlists the household is authorized to use. Cinema ships no channel list and no EPG source.
- PS4 reality: the hardware decoder handles H.264 and HEVC. A stream in another codec is reported as
  unsupported; it is never claimed to work.
- Prior art read for behaviour only (e.g. `Rissx223/PS4-IPTV-Player`): no code copied.

## YouTube (planned, M6 — native)

**Decision: native integration, not launching the separate Playtube package.**

| Candidate | Licence | Verdict |
|---|---|---|
| `LowganDev/PlaytubePS4` | **GPL-3.0** | prior art and reference only. GPL-3.0 cannot be linked into an Apache-2.0 application; copying it would force Cinema to GPL-3.0, which the project's licence constraint forbids without explicit approval. |
| `kidseib/PlaytubePS4-kidsyoutube` | GPL-3.0 (same tree) | same verdict. Its Kids mode is useful as a *behaviour* reference for a restricted YouTube surface. |
| Native request layer in Cinema | first-party, Apache-2.0 | chosen. |

What "native" means concretely, and what it cannot promise:

- Cinema implements the requests its own code needs (search, channel, playlist, playback URLs)
  rather than embedding another client.
- YouTube's public-facing endpoints for this are **undocumented and can change without notice**. The
  integration is therefore isolated behind one adapter with its own feature flag, its own error
  state and no promise in the UI that survives a breakage.
- The PS4 decodes H.264/HEVC only. YouTube increasingly serves VP9/AV1; when no H.264 rendition is
  available the item must be reported unplayable, not "loading" forever.
- Account features (subscriptions, history) require an authenticated session; they land only if a
  lawful, controller-usable path is proven end to end. Until then those controls do not exist in the
  UI. No proxy service of ours is introduced to fake them.
- Nothing here relabels YouTube's service as ours; branding and attribution stay YouTube's.

## Twitch (planned, M7 — feasibility-gated)

- Metadata via the documented Helix API; playback via Twitch's official playback-access-token HLS
  path; decode through the mpv player Cinema already ships.
- Authentication for followed channels uses the OAuth device-code flow, which suits a controller (a
  code on screen, confirmed on a phone) and stores the token in the profile's own directory.
- **No ad circumvention** is implemented or implied: no playlist proxy, no token tricks, no
  third-party ad blocker. Streams that cannot be played without circumvention are out of scope.
- Feasibility verdict is recorded at TWT-01 before any UI is built, because the token path is
  versioned by Twitch and may change.

## Cross-cutting rules

1. A provider that fails must degrade its own rows only — never the whole application.
2. Credentials live with the profile or the connection, never in logs, never in screenshots, never in
   a release note.
3. Every provider records here: licence, what we reuse, what it cannot do. If a licence question has
   no clear answer, the integration waits.
