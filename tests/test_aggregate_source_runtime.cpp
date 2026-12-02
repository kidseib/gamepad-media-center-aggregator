/*
    L0 — the real AggregatedBackend's playback/download source gate.

    Build-only provider/UI dependencies used to keep this class out of the L0
    suite, so the "no URL or credentials for a disabled source" claim rested on
    reading the code. The routing half is now in source_routing.cpp and accepts
    injected child backends for this test, while the methods under test are the
    production implementations.

    It proves:
      * an item whose id names a source that is not configured refuses playback
        and yields an empty download URL and empty auth headers;
      * an enabled source resolves its item, download URL and credentials;
      * when a version path belongs to source B but the row id names source A,
        resolvePlayback, downloadUrlFor and authHeadersFor all choose B through
        RouteTable::childFor.

    Run (the routing unit is included so the file stays standalone, like the
    other L0 files):
      g++ -std=gnu++17 -Wall -pthread
        -Itests/l0_stubs -Iapp/include
        -Ilibrary/borealis/library/include/borealis/extern
        tests/test_aggregate_source_runtime.cpp
        -Wl,--unresolved-symbols=ignore-all -o /tmp/ta && /tmp/ta
*/

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#define AGGREGATE_L0_TEST
#include "../app/src/api/aggregate/source_routing.cpp"

using namespace aggregate;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

struct MockState {
    std::string lastItemId;
};

/// A provider-free backend. Its bound source is the only place it reads a URL
/// or token from, exactly like the real backends' ScopedSource accessors.
class MockSourceBackend : public media::Backend {
public:
    explicit MockSourceBackend(media::BackendType t, std::shared_ptr<MockState> s = nullptr)
        : backendType(t), state(std::move(s)) {}

    media::BackendType type() const override { return backendType; }
    const media::Capabilities& caps() const override { return capabilities; }

    void listSections(media::Then<media::Container<media::Section>>, media::OnError) override {}
    void getHomeHubs(int, bool, media::Then<media::Container<media::Hub>>, media::OnError) override {}
    void getSectionHubs(const std::string&, int, media::Then<media::Container<media::Hub>>, media::OnError) override {}
    void getContinueWatching(int, media::Then<media::Container<media::Hub>>, media::OnError) override {}
    void getItemDetail(const std::string&, bool, media::Then<media::Item>, media::OnError) override {}
    void getLibraryGrid(const std::string&, const media::GridQuery&, size_t, size_t,
        media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getCollectionChildren(
        const std::string&, size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getHubPage(
        const std::string&, size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getChildren(const std::string&, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getNextUp(const std::string&, std::function<void(media::Item, bool)>, media::OnError) override {}
    void getExtras(const std::string&, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getRelated(const std::string&, int, media::Then<media::Container<media::Hub>>, media::OnError) override {}
    void getAllEpisodes(
        const std::string&, bool, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getPersonMedia(const std::string&, int, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void search(const std::string&, media::MediaKind, int, media::Then<media::Container<media::Item>>,
        media::OnError) override {}
    void getRecentlyAdded(
        size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getGenres(const std::string&, media::MediaKind, media::Then<media::Container<media::Section>>,
        media::OnError) override {}
    void getCollections(
        const std::string&, size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getPlaylists(size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void getPlaylistItems(
        const std::string&, size_t, size_t, media::Then<media::Container<media::Item>>, media::OnError) override {}
    void markWatched(const std::string&) override {}
    void markUnwatched(const std::string&) override {}

    media::PlaybackSource resolvePlayback(
        const media::Item& item, const media::Media& version, const media::PlaybackOptions&) override {
        if (state) state->lastItemId = item.ratingKey;
        const std::string base = boundBase();
        const std::string key = version.parts.empty() ? "" : version.parts.front().key;
        return {base + key, "", false, "directplay"};
    }

    std::string imageUrl(const std::string& path, int = 0, int = 0) const override { return path; }

    std::string downloadUrl(const std::string& partKey) const override {
        return boundBase() + partKey + "?download=1";
    }

    HTTP::Header authHeaders() const override {
        const auto* b = binding();
        return {std::string("Authorization: MediaBrowser Token=\"") + (b ? b->token : "") + "\""};
    }

private:
    const media::SourceBinding* binding() const {
        return media::boundSourceFor(media::BackendType::Jellyfin);
    }
    std::string boundBase() const {
        const auto* b = binding();
        return b ? b->url : std::string("unbound://");
    }

    media::BackendType backendType;
    std::shared_ptr<MockState> state;
    inline static const media::Capabilities capabilities{};
};
static_assert(sizeof(MockSourceBackend) > 0, "mock backend must be complete");

static std::unique_ptr<media::Backend> mock(media::BackendType type = media::BackendType::Jellyfin,
    std::shared_ptr<MockState> state = nullptr) {
    return std::make_unique<MockSourceBackend>(type, std::move(state));
}

int main() {
    Source a;
    a.type = media::BackendType::Jellyfin;
    a.id = "A";
    a.name = "Mock A";
    a.url = "http://127.0.0.1:8096";
    a.token = "token-A";
    a.userId = "user-a";

    Source b;
    b.type = media::BackendType::Jellyfin;
    b.id = "B";
    b.name = "Mock B";
    b.url = "http://127.0.0.1:8097";
    b.token = "token-B";
    b.userId = "user-b";

    auto stateA = std::make_shared<MockState>();
    auto stateB = std::make_shared<MockState>();
    std::vector<std::unique_ptr<media::Backend>> children;
    children.push_back(mock(media::BackendType::Jellyfin, stateA));
    children.push_back(mock(media::BackendType::Jellyfin, stateB));
    AggregatedBackend backend({a, b}, std::move(children), 20);
    CHECK(backend.sourceCount() == 2);

    media::Item row;
    row.ratingKey = backend.encodeId(0, "native-a");
    row.title = "Arrival";
    row.type = media::mediaTypeMovie;
    CHECK(backend.sourceOf(row.ratingKey) == 0);

    media::Media version;
    media::Part part;
    part.key = "/media/Movies/Arrival.mkv";
    version.parts.push_back(part);

    // The row says source A, but this version path is recorded as B's. All
    // three follow-up paths must select B, not the row's stale source.
    backend.seedRouteForTest(part.key, 1, "native-b");
    const int hint = backend.sourceOf(row.ratingKey);
    const std::string download = backend.downloadUrlFor(part.key, hint);
    const auto headers = backend.authHeadersFor(part.key, hint);
    CHECK(download == "http://127.0.0.1:8097/media/Movies/Arrival.mkv?download=1");
    CHECK(headers.size() == 1);
    CHECK(headers.front().find("token-B") != std::string::npos);
    CHECK(headers.front().find("token-A") == std::string::npos);

    const media::PlaybackSource play = backend.resolvePlayback(row, version, {});
    CHECK(play.url == "http://127.0.0.1:8097/media/Movies/Arrival.mkv");
    CHECK(play.url.find("127.0.0.1:8096") == std::string::npos);
    // The selected child receives the native item id registered for that path,
    // not source A's id from the clicked row.
    CHECK(stateB->lastItemId == "native-b");
    CHECK(stateA->lastItemId.empty());

    // A disabled source is simply not one of the backend's children. Its
    // source-keyed id must not fall through to A (or any configured source).
    std::vector<std::unique_ptr<media::Backend>> onlyA;
    onlyA.push_back(mock());
    AggregatedBackend disabled({a}, std::move(onlyA), 20);
    media::Item gone = row;
    gone.ratingKey = encodeItemId("B", "native-b");
    CHECK(disabled.sourceOf(gone.ratingKey) == kMissingSource);
    CHECK(disabled.downloadUrlFor(part.key, disabled.sourceOf(gone.ratingKey)).empty());
    CHECK(disabled.authHeadersFor(part.key, disabled.sourceOf(gone.ratingKey)).empty());
    CHECK(disabled.downloadUrlFor(part.key, kMissingSource).empty());
    CHECK(disabled.authHeadersFor(part.key, kMissingSource).empty());
    bool refused = false;
    try {
        (void)disabled.resolvePlayback(gone, version, {});
    } catch (const std::runtime_error& e) {
        refused = std::string(e.what()).find("switched off") != std::string::npos;
    }
    CHECK(refused);

    // The enabled source still resolves its own path and credentials.
    media::Media own = version;
    own.parts.front().key = "/media/Movies/Heat.mkv";
    CHECK(disabled.downloadUrlFor(own.parts.front().key, 0) ==
          "http://127.0.0.1:8096/media/Movies/Heat.mkv?download=1");
    CHECK(disabled.authHeadersFor(own.parts.front().key, 0).front().find("token-A") != std::string::npos);

    std::printf("test_aggregate_source_runtime: %d checks passed\n", checks);
    return 0;
}
