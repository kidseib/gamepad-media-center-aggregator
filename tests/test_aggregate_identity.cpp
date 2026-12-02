/// L0: aggregated item identity is source-keyed (SRC-01).
///
/// A reorder must not change what an already persisted id means. Old ids keep
/// decoding through the frozen legacy index, and a source that is gone must
/// resolve to nothing rather than to whichever source sits in its old slot.

#include <api/aggregate/identity.hpp>
#include <api/aggregate/order.hpp>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

static int checks = 0;
#define CHECK(x)                                                                 \
    do {                                                                         \
        ++checks;                                                                \
        if (!(x)) {                                                              \
            std::cerr << "FAIL line " << __LINE__ << ": " #x << std::endl;       \
            return 1;                                                            \
        }                                                                        \
    } while (0)

using namespace aggregate;

/// The frozen old index of each browsed source, in browse order. This is what
/// AggregatedBackend gives decodeId(): the baseline captured at first run.
static std::vector<int> legacyOf(const std::vector<std::string>& browse, const std::vector<std::string>& baseline) {
    std::vector<int> out;
    for (const auto& id : browse) {
        auto at = std::find(baseline.begin(), baseline.end(), id);
        out.push_back(at == baseline.end() ? -1 : (int)std::distance(baseline.begin(), at));
    }
    return out;
}

int main() {
    // New ids name the source, not its position.
    {
        const std::string id = encodeItemId("jellyfin-1", "abc:42");
        CHECK(id == "agg:sjellyfin-1:abc:42");
        ParsedItemId p;
        CHECK(parseItemId(id, p));
        CHECK(p.item && !p.legacy);
        CHECK(p.sourceId == "jellyfin-1");
        CHECK(p.native == "abc:42");  // native ids may contain colons
    }
    // A source id with the delimiter survives the round trip.
    {
        const std::string source = "plex:a%b c";
        ParsedItemId p;
        CHECK(parseItemId(encodeItemId(source, "9"), p));
        CHECK(p.sourceId == source);
        CHECK(p.native == "9");
    }
    // Foreign ids and combined keys are not item ids.
    {
        ParsedItemId p;
        CHECK(!parseItemId("/media/Movies/Arrival.mkv", p));
        CHECK(!parseItemId("agg:all:movie", p));
        CHECK(!parseItemId("agg:", p));
        CHECK(!parseItemId("agg:s:", p));
        CHECK(!parseItemId("agg:12", p));
        CHECK(!parseItemId("agg:sbad%:1", p));
    }
    // Old numeric ids still parse, with their index and native id.
    {
        ParsedItemId p;
        CHECK(parseItemId("agg:2:lib-77", p));
        CHECK(p.item && p.legacy);
        CHECK(p.legacyIndex == 2);
        CHECK(p.native == "lib-77");
    }
    // Reordering sources does not retarget a source-keyed id.
    {
        std::vector<std::string> before{"jellyfin-1", "plex-2"};
        std::vector<int> legacyBefore{0, 1};
        ParsedItemId p;
        CHECK(parseItemId(encodeItemId("plex-2", "x"), p));
        CHECK(resolveSource(p, before, legacyBefore) == 1);
        // Plex moves to the top: the id still names Plex, now at index 0.
        std::vector<std::string> after{"plex-2", "jellyfin-1"};
        std::vector<int> legacyAfter{1, 0};
        CHECK(resolveSource(p, after, legacyAfter) == 0);
    }
    // An old index resolves through the frozen baseline, not today's order.
    {
        std::vector<std::string> now{"plex-2", "jellyfin-1"};
        std::vector<int> frozen{1, 0};  // jellyfin was 0, plex was 1 when written
        ParsedItemId old;
        CHECK(parseItemId(encodeLegacyId(0, "lib-1"), old));
        const int child = resolveSource(old, now, frozen);
        CHECK(child == 1);
        CHECK(now[(size_t)child] == "jellyfin-1");
    }
    // A source that is no longer configured resolves to nothing; it must not
    // borrow the source now occupying its old index.
    {
        std::vector<std::string> now{"plex-2"};
        std::vector<int> frozen{-1};  // plex added after the format change
        ParsedItemId old;
        CHECK(parseItemId(encodeLegacyId(0, "lib-1"), old));
        CHECK(resolveSource(old, now, frozen) == -1);
        ParsedItemId gone;
        CHECK(parseItemId(encodeItemId("emby-3", "lib-1"), gone));
        CHECK(resolveSource(gone, now, frozen) == -1);
    }
    // New ids are independent of how many sources existed before them.
    {
        ParsedItemId p;
        CHECK(parseItemId(encodeItemId("stremio", "tt0111161"), p));
        CHECK(p.sourceId == "stremio");
        CHECK(p.native == "tt0111161");
    }
    // Live configuration change, through the same selection rule the app uses:
    // AppConfig::buildUnifiedSources() calls chooseSources(), so switching B off
    // must remove it from the rebuilt list. B's already-encoded rows then
    // resolve to nothing, and an old index id for it does not fall through to
    // "A", the source now occupying index 0.
    {
        std::vector<SourceChoice> configured{
            {"A", "jellyfin", true, true},
            {"B", "plex", true, true},
        };
        const std::vector<std::string> baseline{"A", "B"};
        auto before = chooseSources(configured, defaultPreference());
        std::vector<std::string> idsBefore;
        for (size_t i : before) idsBefore.push_back(configured[i].id);
        CHECK(idsBefore == (std::vector<std::string>{"A", "B"}));

        ParsedItemId rowOfB;
        CHECK(parseItemId(encodeItemId("B", "movie-7"), rowOfB));
        CHECK(resolveSource(rowOfB, idsBefore, legacyOf(idsBefore, baseline)) == 1);

        configured[1].enabled = false;  // the live Sources change
        auto after = chooseSources(configured, defaultPreference());
        std::vector<std::string> idsAfter;
        for (size_t i : after) idsAfter.push_back(configured[i].id);
        CHECK(idsAfter == (std::vector<std::string>{"A"}));
        CHECK(resolveSource(rowOfB, idsAfter, legacyOf(idsAfter, baseline)) == -1);

        ParsedItemId oldRowOfB;
        CHECK(parseItemId(encodeLegacyId(1, "movie-7"), oldRowOfB));
        CHECK(resolveSource(oldRowOfB, idsAfter, legacyOf(idsAfter, baseline)) == -1);

        // The baseline froze B's slot even while it was off, so switching it
        // back on decodes its earlier numeric id again.
        configured[1].enabled = true;
        auto restored = chooseSources(configured, defaultPreference());
        std::vector<std::string> idsRestored;
        for (size_t i : restored) idsRestored.push_back(configured[i].id);
        CHECK(idsRestored == (std::vector<std::string>{"A", "B"}));
        CHECK(resolveSource(oldRowOfB, idsRestored, legacyOf(idsRestored, baseline)) == 1);
    }
    // A reorder through the same selection rule keeps a previously written id
    // on its own source, while the old numeric id follows the frozen baseline.
    {
        std::vector<SourceChoice> configured{
            {"A", "jellyfin", true, true},
            {"B", "plex", true, true},
        };
        const std::vector<std::string> baseline{"A", "B"};
        auto before = chooseSources(configured, defaultPreference(), {"A", "B"});
        std::vector<std::string> idsBefore;
        for (size_t i : before) idsBefore.push_back(configured[i].id);
        CHECK(idsBefore == (std::vector<std::string>{"A", "B"}));

        ParsedItemId saved;
        CHECK(parseItemId(encodeItemId("A", "lib-9"), saved));
        CHECK(resolveSource(saved, idsBefore, legacyOf(idsBefore, baseline)) == 0);

        auto after = chooseSources(configured, defaultPreference(), {"B", "A"});
        std::vector<std::string> idsAfter;
        for (size_t i : after) idsAfter.push_back(configured[i].id);
        CHECK(idsAfter == (std::vector<std::string>{"B", "A"}));
        CHECK(resolveSource(saved, idsAfter, legacyOf(idsAfter, baseline)) == 1);  // still A

        ParsedItemId oldRowA;
        CHECK(parseItemId(encodeLegacyId(0, "lib-9"), oldRowA));
        CHECK(resolveSource(oldRowA, idsAfter, legacyOf(idsAfter, baseline)) == 1);  // still A
    }
    // A backend that cannot decode aggregator ids must recognise them instead
    // of sending them on as native ids to the active server.
    {
        CHECK(isAggregatedItemId(encodeItemId("A", "lib-1")));
        CHECK(isAggregatedItemId(encodeLegacyId(1, "lib-1")));
        CHECK(!isAggregatedItemId("lib-1"));
        CHECK(!isAggregatedItemId("agg:all:movie"));
    }
    // A row the backend could not attribute (orphan) resolves to nothing.
    {
        ParsedItemId orphan;
        CHECK(parseItemId(encodeItemId(kOrphanSourceId, "x"), orphan));
        CHECK(resolveSource(orphan, {"A"}, {0}) == -1);
    }

    std::cout << "test_aggregate_identity: " << checks << " checks passed" << std::endl;
    return 0;
}
