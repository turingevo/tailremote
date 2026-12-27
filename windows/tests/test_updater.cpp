#include "updater/Updater.h"
#include <cstdio>

using namespace tv::updater;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main() {
    // Numeric semver ordering
    CHECK(isNewerVersion("2.5.1", "2.5.0"));
    CHECK(!isNewerVersion("2.5.0", "2.5.0"));
    CHECK(!isNewerVersion("2.4.9", "2.5.0"));

    // Fork +wmx.N build metadata ordering
    CHECK(isNewerVersion("2.5.0+wmx.5", "2.5.0+wmx.4"));
    CHECK(!isNewerVersion("2.5.0+wmx.4", "2.5.0+wmx.4"));
    CHECK(!isNewerVersion("2.5.0+wmx.3", "2.5.0+wmx.4"));
    CHECK(isNewerVersion("2.5.1+wmx.1", "2.5.0+wmx.4"));
    CHECK(isNewerVersion("2.5.1", "2.5.0+wmx.4"));
    CHECK(isNewerVersion("2.6.0", "2.5.0+wmx.4"));

    // A plain upstream release for the same base is not newer than a fork build
    CHECK(!isNewerVersion("2.5.0", "2.5.0+wmx.4"));
    CHECK(!isNewerVersion("v2.5.0+wmx.4", "2.5.0+wmx.4"));
    CHECK(isNewerVersion("2.5.0+wmx.4", "2.5.0"));

    // Prerelease rules preserved
    CHECK(isNewerVersion("2.5.0-rc.2", "2.5.0-rc.1"));
    CHECK(isNewerVersion("2.5.0", "2.5.0-rc.1"));
    CHECK(!isNewerVersion("2.5.0-rc.1", "2.5.0"));

    std::puts("test_updater: ALL PASSED");
    return 0;
}
