#include "action.h"
#include "fcitx.h"
#include "inputcontexttoken.h"
#include "json.h"
#include <emscripten.h>
#include <fcitx/action.h>
#include <fcitx/menu.h>
#include <fcitx/statusarea.h>
#include <fcitx/userinterfacemanager.h>

#include <utility>

namespace fcitx {

namespace {

uint32_t statusAreaGeneration = 0;

json actionToJson(Action *action, InputContext *ic) {
    json j{{"id", action->id()},
           {"desc", action->shortText(ic)},
           {"icon", action->icon(ic)}};
    if (action->isSeparator()) {
        j["separator"] = true;
    }
    if (action->isCheckable()) {
        j["checked"] = action->isChecked(ic);
    }
    if (auto *menu = action->menu()) {
        auto children = json::array();
        for (auto *subaction : menu->actions()) {
            children.push_back(actionToJson(subaction, ic));
        }
        j["children"] = std::move(children);
    }
    return j;
}

json menuActionsToJson(InputContext *ic) {
    auto actions = json::array();
    auto &statusArea = ic->statusArea();
    for (auto *action : statusArea.allActions()) {
        if (!action->id()) {
            // Not registered with UI manager.
            continue;
        }
        actions.push_back(actionToJson(action, ic));
    }
    return actions;
}

} // namespace

std::optional<json> statusAreaData(InputContext *inputContext) {
    if (!inputContext->hasFocus()) {
        return std::nullopt;
    }
    if (++statusAreaGeneration == 0) {
        ++statusAreaGeneration;
    }
    return json{{"inputContext", inputContextToken(*inputContext)},
                {"generation", statusAreaGeneration},
                {"actions", menuActionsToJson(inputContext)}};
}

void notifyStatusArea(InputContext *inputContext) {
    auto statusArea = statusAreaData(inputContext);
    if (!statusArea) {
        return;
    }
    auto data = dumpJson(*statusArea);
    EM_ASM(fcitx.updateStatusArea(JSON.parse(UTF8ToString($0))), data.c_str());
}

InputContext *statusAreaInputContext(std::string_view inputContext,
                                     uint32_t generation) {
    if (generation != statusAreaGeneration) {
        return nullptr;
    }
    return findInputContext(instance.get(), inputContext);
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void activate_menu_action(int id, const char *inputContext,
                                               uint32_t generation) {
    if (!inputContext || !*inputContext) {
        return;
    }
    if (auto *ic = statusAreaInputContext(inputContext, generation)) {
        if (auto *action =
                instance->userInterfaceManager().lookupActionById(id)) {
            action->activate(ic);
        }
    }
}
}
} // namespace fcitx
