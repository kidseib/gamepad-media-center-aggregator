# Unified library (Alpha 2)

Cinema browses every enabled source at once. This is the implementation note for that layer: what it
does, why the matching rules are what they are, and what it does *not* do yet.

Code: `app/include/api/aggregate/` (identity, matching, merging, ordering, binding) and
`app/src/api/aggregate/aggregated_backend.cpp` (the backend the UI talks to).

## Why it fits the existing app

The UI has always talked to one `media::Backend` (`AppConfig::instance().backend()`). Alpha 2 adds
`aggregate::AggregatedBackend`, which *is* a `media::Backend`, and makes `AppConfig::backend()`
return it when more than one source is configured. Nothing in the views, the player, the downloads
or the settings had to be rewritten: Home, Movies, Shows, Search and the detail pages call the same
verbs they always did.

```
UI ──► AggregatedBackend ──┬─► JellyfinBackend  (server A)
                           ├─► JellyfinBackend  (server B)
                           ├─► PlexBackend
                           └─► StremioBackend   (account X, its own add-ons)
```

## One connection per child

Every backend used to read the *active* server's url/token/user from `AppConfig`. A child now runs
inside a `media::ScopedSource` binding (`aggregate/binding.hpp`): a thread-local pointer installed
for the duration of the synchronous entry into the child, which its accessors consult first.

That works because each backend reads its connection details synchronously and captures them into
its own `brls::async` work; the scope therefore never needs to cover the callback, and a background
worker can only ever fall back to the active source — never pick up another source's credentials.

Stremio is different: its add-on list and auth key are per account, not per request, so
`AddonEngine::bindSources()` pins an engine to one account at construction. A bound engine never
re-syncs the account's collection, because that would overwrite the active account's stored list.

## Fan-out, deadline, partial results

Every multi-source verb (`listSections`, `getHomeHubs`, `getContinueWatching`, `getLibraryGrid` on a
combined section, `search`, `getAllEpisodes`) fans out to all children and collects what arrives:

- each child answers on the UI thread (its own `brls::sync`) and marks its slot;
- a `Fanout` counter delivers the results **once**, either when the last child answered or when the
  deadline (8 s) expires — whichever comes first;
- a child that errors, is offline or is slow simply contributes nothing;
- a rebuilt backend (`resetBackend()`) flips a lifetime flag, and late callbacks are dropped.

The per-call thread that arms the deadline is short-lived and only waits on a condition variable.

## Identity and matching (`aggregate/match.hpp`)

A row's identity is its kind (movie/series), its provider ids (IMDB/TMDB/TVDB) and, failing those,
its normalized title plus year.

| Case | Result |
|---|---|
| Both sides name the same IMDB/TMDB/TVDB id | merge |
| Both name the same kind of id with **different** values | **never** merge (hard veto) |
| Same normalized title, both years known, within 1 year | merge |
| Same normalized title, a year missing on either side, no ids | **never** merge |
| Movie vs series with the same name | **never** merge |
| Episodes: same season and episode, both numbers positive | merge |
| Episodes: different season, season 0 specials, unknown number (0/absent) | **never** merge |

`normalizeTitle()` folds accents, `&`→`and`, punctuation, a trailing year and a leading article
(`the`, `le`, `la`…). Merging is intentionally conservative: a visible duplicate is a cosmetic
problem, a wrong merge is a data problem (wrong film, wrong resume position, wrong episode).

Provider ids come from what each backend already receives: Jellyfin/Emby `ProviderIds`, Plex
`Guid[]`, Stremio's IMDB id (folded into its opaque rating key). They are stored on the neutral
`Item::providerIds` field (`guid` keeps its old, single-value meaning — Plex's watchlist depends on
it).

## Merging (`aggregate/merge.hpp`)

Sources are visited in preference order, so the first sighting owns the row:

- the preferred source keeps its artwork, summary, title, ratings and library;
- the others only fill gaps (`mergeInto` never overwrites) and append their playback files;
- appended files are labelled with their provider ("Stremio · 1080p · HEVC"), so manual selection
  stays possible and the user knows what they are choosing;
- the furthest resume position and the highest view count win;
- an identical file (same part URL) is never appended twice.

Merged shows remember which children carry them (`members`), so `getAllEpisodes` can ask each and
merge the answers per `(season, episode)` slot.

## Ordering (`aggregate/order.hpp`)

Default: `jellyfin → emby → plex → stremio`, overridable with `cinema_source_order`, and a specific
server can be pinned with `cinema_source_order` + ids. The order decides which source owns a merged
row and which file automatic picks take; Stremio is therefore the fallback for a title an owned
library already has. Manual selection is untouched.

## Routing

Merged rows carry `agg:s<source id>:<native id>` ids, where the source id is the stable
`AppServer` id (escaped if it contains the delimiter). Reordering Sources therefore never changes
what a saved offline-cache entry, watchlist row, download or link means. Old `agg:<index>:<native
id>` rows still decode, through `cinema_source_id_baseline` frozen once at startup, never through
today's order — and an id whose source is switched off or removed resolves to nothing rather than to
the source now occupying that index.

Every follow-up verb (`getItemDetail`, `getChildren`, `getAllEpisodes`, `getNextUp`,
`resolvePlayback`, `markWatched`, `reportProgress`, `getSubtitles`, watchlist) decodes the id and
routes to that source with the native id, inside its binding. Rows without the prefix (offline
cache, a saved link) route to the preferred source, exactly as a single-source install would.

A switched-off source's rows leave an open Home/Movies/Search immediately: `AppConfig` fires one
`sourcesChanged` signal on enable/disable, reorder and server removal, and the library-owning tabs
reload. A detail page of an item from that source becomes a clean "source unavailable" page (no
Play/Download), and queued downloads of it fail at once instead of retrying. `downloadUrlFor` and
`authHeadersFor` produce nothing for a missing source.

`resolvePlayback` prefers the route recorded for the chosen file's part URL, so playing a Stremio
file of a merged title talks to Stremio; progress is then reported to both that source and the row's
owner, each with its own id.

## Combined sections

`listSections` returns, in order: `All movies` and `All shows` (when more than one source is
configured), then each source's own libraries, titled `"<library> · <source name>"`. The UI's
existing tabs (Suggestions/Collections/Genres) still work for a source's section; a combined section
falls back to the UI's own sub-tabs.

Combined pagination is an incrementally growing merge: each page asks every source only for rows
no source has sent yet, then slices the merged list. `TotalRecordCount` is the sum of sources while
any source still has rows left, i.e. an upper bound — see AGG-01.

## Source scope and partial loads (SRC-02/SRC-04)

`media::GridQuery::sourceId` scopes a combined grid to one configured source, named by its stable
AppServer id (never a list position). The aggregator resolves the id against its children, keeps
only that child's libraries of the requested kind and pages that source alone; plain backends ignore
the field. The scope is part of the grid cache key (`aggregate::gridCacheKey`), so switching filters
cannot serve the unfiltered merge from the cache, and a saved id that no longer exists falls back to
all sources in the UI.

When an unfiltered combined grid is not whole, `AggregatedBackend::gridReport` returns the asked and
answered source counts plus the names that failed, and `aggregate::gridCoverageNote` turns that plus
the configured-but-inactive sources into one diagnostics line: a failure reads `did not answer`, a
household choice reads `is switched off`, and a complete load or single-source install says nothing.
The grid itself does not guess from a short page: the report comes from the per-source reply flags.

## Settings

Stored in the config file (no UI yet, BL-020):

| Key | Meaning |
|---|---|
| `cinema_unified` | `true` (default) browses every source at once; `false` restores Alpha 1 |
| `cinema_source_order` | provider preference, default `["jellyfin","emby","plex","stremio"]` |
| `cinema_disabled_sources` | server ids excluded from the unified library |

Log lines to watch on the console: `aggregate: source #N …` at construction,
`config: unified library over N sources`, `aggregate: playing '<title>' from source #N`.

## Known limits

- Combined pagination and its total are approximate (BL-017).
- Downloads, playback and their credentials follow `(path, source)` through the same route table;
  an id with no source of its own uses the only source that serves the path, or the preferred one
  when the path is ambiguous (logged). The legacy one-argument URL/header helpers still fall back to
  the preferred source when no route is recorded.
- Person pages, collections and playlists are per source, routed but never merged (BL-019).
- Combined section titles are English for now (BL-021).
- Subtitles for a merged row follow the source that owns the row (or the one just played).

## Tests

```sh
g++ -std=gnu++17 -Wall -Iapp/include -Ilibrary/borealis/library/include/borealis/extern \
    tests/test_aggregate_match.cpp -o /tmp/tam && /tmp/tam
g++ -std=gnu++17 -Wall -Iapp/include -Ilibrary/borealis/library/include/borealis/extern \
    tests/test_aggregate_merge.cpp -o /tmp/tam2 && /tmp/tam2
```

`tests/test_grid_source_filter.cpp` adds the stable source lookup, the filter-aware cache key, the
per-kind task selection, per-source coverage (duplicate libraries count once) and the partial-load
wording. These prove matching, merging, ordering and scope rules. They prove nothing about the
network, the UI or the console; see `docs/TESTING.md` for the levels.
