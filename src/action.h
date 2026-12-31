#pragma once

#include "json.h"

#include <fcitx/inputcontext.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace fcitx {

std::optional<json> statusAreaData(InputContext *inputContext);
void notifyStatusArea(InputContext *inputContext);
InputContext *statusAreaInputContext(std::string_view inputContext,
                                     uint32_t generation);

} // namespace fcitx
