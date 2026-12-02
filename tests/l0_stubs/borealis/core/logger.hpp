#pragma once

// L0-only stand-in for Borealis' logger: the routing unit uses it for diagnostics
// only, and the test asserts behaviour, never log formatting.
namespace brls {
class Logger {
public:
    template <typename... Args>
    static void info(const char*, Args&&...) {}
    template <typename... Args>
    static void warning(const char*, Args&&...) {}
    template <typename... Args>
    static void error(const char*, Args&&...) {}
    template <typename... Args>
    static void debug(const char*, Args&&...) {}
};
}  // namespace brls
