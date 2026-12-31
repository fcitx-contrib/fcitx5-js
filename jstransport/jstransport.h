#pragma once

#include "../src/json.h"

#include <emscripten.h>

#include <string>
#include <string_view>
#include <utility>

namespace fcitx {

inline void sendEventToKeyboard(const std::string &event) {
    EM_ASM(fcitx.sendEventToKeyboard(UTF8ToString($0)), event.c_str());
}

/// Build a message for page/keyboard.ts.
inline json makeEvent(std::string_view type) { return json{{"type", type}}; }

/// @overload
inline json makeEvent(std::string_view type, json data) {
    return json{{"type", type}, {"data", std::move(data)}};
}

inline void sendJsonEventToKeyboard(const json &event) {
    sendEventToKeyboard(dumpJson(event));
}

} // namespace fcitx
