#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace fcitx {

using json = nlohmann::json;

class Configuration;

/// Parse JSON that crossed the JavaScript/WebAssembly boundary.
///
/// Malformed input yields an empty optional instead of throwing through an
/// exported C function; callers decide how to react.
[[nodiscard]] inline std::optional<json> parseJson(std::string_view text) {
    auto parsed = json::parse(text.begin(), text.end(), nullptr, false);
    if (parsed.is_discarded()) {
        return std::nullopt;
    }
    return parsed;
}

/// Serialize JSON for JavaScript.
///
/// Invalid UTF-8 is replaced with U+FFFD so dump() cannot throw type_error.316
/// where the error would be unhandled.
inline std::string dumpJson(const json &value) {
    return value.dump(-1, ' ', false, json::error_handler_t::replace);
}

/// Convert the configuration description and its current values for the web
/// configuration UI.
json configToJson(const Configuration &config);

/// Convert only the current values of a configuration.
json configValueToJson(const Configuration &config);

} // namespace fcitx
