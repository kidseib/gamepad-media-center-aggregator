/*
    L0 — a real provider backend behind AggregatedBackend's source gate.

    The aggregate routing test proves the gate with provider-free children.
    This one uses the actual jellyfin::JellyfinBackend implementation: its
    downloadUrl(), authHeaders() and direct-play resolvePlayback() read the
    media::SourceBinding that AggregatedBackend::withBinding() installs, so a
    disabled source cannot produce a URL, a token or credentials.

    It proves:
      * an id whose source is absent refuses playback and yields an empty
        download URL and empty auth headers, even though the configured source
        has a real provider child;
      * the enabled source's real provider emits its own signed direct-play
        URL and MediaBrowser credential header;
      * a row from source A whose version path is served by source B selects B
        through the same RouteTable::childFor policy for resolvePlayback,
        downloadUrlFor and authHeadersFor.

    The runner compiles app/src/api/jellyfin/backend.cpp into a separate object
    and strips that object's .init_array before linking. This test links with
    --unresolved-symbols=ignore-all because the provider TU also contains the
    browsing/HTTP half; its global static C++ objects would otherwise resolve
    their constructors to null in this L0 link. The methods exercised here do
    not depend on those globals, and the production binary keeps its normal
    initialization. AppVersion/AppConfig stubs supply only the client metadata
    the real authValue() formats.

    Run: ./tests/run.sh (the runner supplies the provider object and flags).
*/

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#define AGGREGATE_L0_TEST
#include "../app/src/api/aggregate/source_routing.cpp"
#include "../app/include/api/jellyfin/backend.hpp"
#include "../app/include/utils/config.hpp"

using namespace aggregate;

// The provider's authValue() formats these. Keep them deterministic so the
// assertions check the real header builder, not a mock of it.
std::string AppVersion::getPackageName() { return "GMCACinema"; }
std::string AppVersion::getDeviceName() { return "L0 provider"; }
std::string AppVersion::getVersion() { return "2.2.4-l0"; }
// AppConfig is default-constructed inside the provider's authValue(); its
// out-of-line destructor is the only AppConfig symbol the provider object
// needs at this link boundary.
AppConfig::~AppConfig() = default;

static int checks = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

static bool hasHeader(const HTTP::Header& headers, const std::string& needle) {
    for (const auto& h : headers)
        if (contains(h, needle)) return true;
    return false;
}

int main() {
    Source a;
    a.type = media::BackendType::Jellyfin;
    a.id = "source-a";
    a.name = "Real Jellyfin A";
    a.url = "http://127.0.0.1:8096";
    a.token = "token-a";
    a.userId = "user-a";

    Source b;
    b.type = media::BackendType::Jellyfin;
    b.id = "source-b";
    b.name = "Real Jellyfin B";
    b.url = "http://127.0.0.1:8097";
    b.token = "token-b";
    b.userId = "user-b";

    std::vector<std::unique_ptr<media::Backend>> children;
    children.push_back(std::make_unique<jellyfin::JellyfinBackend>());
    children.push_back(std::make_unique<jellyfin::JellyfinBackend>());
    AggregatedBackend backend({a, b}, std::move(children), 20);
    CHECK(backend.sourceCount() == 2);

    const std::string pathA = "/Videos/item-a/stream?static=true&mediaSourceId=ms-a";
    const std::string pathB = "/Videos/item-b/stream?static=true&mediaSourceId=ms-b";
    const std::string urlA = a.url + pathA + "&api_key=token-a";
    const std::string urlB = b.url + pathB + "&api_key=token-b";

    media::Item row;
    row.ratingKey = backend.encodeId(0, "native-a");
    row.title = "Arrival";
    row.type = media::mediaTypeMovie;
    CHECK(backend.sourceOf(row.ratingKey) == 0);

    media::Media version;
    media::Part part;
    part.key = pathA;
    version.parts.push_back(part);

    // Enabled source A: the real JellyfinBackend builds the URL and headers
    // under A's binding.
    const std::string ownDownload = backend.downloadUrlFor(pathA, 0);
    CHECK(ownDownload == urlA);
    const auto ownHeaders = backend.authHeadersFor(pathA, 0);
    CHECK(ownHeaders.size() == 4);
    CHECK(hasHeader(ownHeaders, "Authorization: MediaBrowser Client=\"GMCACinema\""));
    CHECK(hasHeader(ownHeaders, "Device=\"L0 provider\""));
    CHECK(hasHeader(ownHeaders, "Version=\"2.2.4-l0\""));
    CHECK(hasHeader(ownHeaders, "Token=\"token-a\""));
    CHECK(!hasHeader(ownHeaders, "token-b"));

    const media::PlaybackSource ownPlay = backend.resolvePlayback(row, version, {});
    CHECK(ownPlay.url == urlA);
    CHECK(!ownPlay.isTranscode);
    CHECK(ownPlay.playMethod == "directplay");
    CHECK(!contains(ownPlay.url, "token-b"));

    // A row from A whose version path is registered to B must use B for all
    // three follow-up paths. These are both real provider children, so a URL
    // with B's base/token can only come from B's bound provider implementation.
    backend.seedRouteForTest(pathB, 1, "native-b");
    const std::string routedDownload = backend.downloadUrlFor(pathB, 0);
    CHECK(routedDownload == urlB);
    const auto routedHeaders = backend.authHeadersFor(pathB, 0);
    CHECK(routedHeaders.size() == 4);
    CHECK(hasHeader(routedHeaders, "Token=\"token-b\""));
    CHECK(!hasHeader(routedHeaders, "token-a"));

    media::Media otherVersion;
    media::Part otherPart;
    otherPart.key = pathB;
    otherVersion.parts.push_back(otherPart);
    const media::PlaybackSource routedPlay = backend.resolvePlayback(row, otherVersion, {});
    CHECK(routedPlay.url == urlB);
    CHECK(!contains(routedPlay.url, "127.0.0.1:8096"));
    CHECK(!contains(routedPlay.url, "token-a"));

    // B is switched off in this aggregate: A is the only configured/connected
    // child. B's id must resolve to no child, and the real A provider must not
    // be asked to fill in B's file or credentials.
    std::vector<std::unique_ptr<media::Backend>> onlyA;
    onlyA.push_back(std::make_unique<jellyfin::JellyfinBackend>());
    AggregatedBackend disabled({a}, std::move(onlyA), 20);
    media::Item gone = row;
    gone.ratingKey = encodeItemId("source-b", "native-b");
    CHECK(disabled.sourceOf(gone.ratingKey) == kMissingSource);
    CHECK(disabled.downloadUrlFor(pathB, disabled.sourceOf(gone.ratingKey)).empty());
    CHECK(disabled.authHeadersFor(pathB, disabled.sourceOf(gone.ratingKey)).empty());
    CHECK(disabled.downloadUrlFor(pathB, kMissingSource).empty());
    CHECK(disabled.authHeadersFor(pathB, kMissingSource).empty());
    bool refused = false;
    try {
        (void)disabled.resolvePlayback(gone, otherVersion, {});
    } catch (const std::runtime_error& e) {
        refused = contains(e.what(), "switched off");
    }
    CHECK(refused);

    // The same aggregate still serves its enabled source with the real
    // provider's own URL and token; disabling B cannot poison A's path.
    const std::string enabledDownload = disabled.downloadUrlFor(pathA, 0);
    CHECK(enabledDownload == urlA);
    const auto enabledHeaders = disabled.authHeadersFor(pathA, 0);
    CHECK(hasHeader(enabledHeaders, "Token=\"token-a\""));
    CHECK(!hasHeader(enabledHeaders, "token-b"));

    std::printf("test_provider_source_runtime: %d checks passed\n", checks);
    return 0;
}
