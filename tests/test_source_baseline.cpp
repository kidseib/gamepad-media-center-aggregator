/*
    L0 — the source-id baseline marker must be safe before any Cinema setting
    exists. AppConfig::init() reads it with a null `setting` on a fresh install,
    and json::value()/at() on null throws; that was a startup crash. These
    checks pin the null-safe read and the one value that freezes the baseline.
*/

#include <cstdio>

#include "utils/source_baseline.hpp"

using nlohmann::json;

static int checks = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        ++checks;                                                       \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                   \
        }                                                               \
    } while (0)

int main() {
    // Fresh install: `setting` is json null until the first preference is saved.
    CHECK(!source_baseline::isFrozenBrowsable(json()));
    // An old/empty settings object has no marker.
    CHECK(!source_baseline::isFrozenBrowsable(json::object()));
    // A wrong type or wrong value must rebuild rather than crash or freeze.
    CHECK(!source_baseline::isFrozenBrowsable(json{{source_baseline::kOrderKey, 1}}));
    CHECK(!source_baseline::isFrozenBrowsable(json{{source_baseline::kOrderKey, "display"}}));
    // Only the explicit browsable marker freezes the saved order.
    CHECK(source_baseline::isFrozenBrowsable(json{{source_baseline::kOrderKey, source_baseline::kBrowsable}}));

    std::printf("test_source_baseline: %d checks passed\n", checks);
    return 0;
}
