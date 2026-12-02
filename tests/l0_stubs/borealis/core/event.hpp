#pragma once

#include <functional>

// L0-only: the routing test includes api/backend.hpp, whose HTTP declarations
// name this event type. It never fires or subscribes to one.
namespace brls {
template <typename... Args>
class Event {
public:
    using Callback = std::function<void(Args...)>;
    template <typename F>
    void fire(Args...) {}
};
}  // namespace brls
