#include "fcitx.h"
#include "isocodes.h"
#include "json.h"
#include <emscripten.h>
#include <fcitx-utils/i18n.h>
#include <fcitx/inputmethodentry.h>
#include <fcitx/inputmethodmanager.h>

#include <string>
#include <utility>
#include <vector>

#define ISO_639_3_DOMAIN "iso_639-3"

namespace fcitx {
#ifdef ENABLE_KEYBOARD
extern IsoCodes isoCodes;
#endif

static json inputMethodToJson(const InputMethodEntry *entry) {
    const auto &displayName = !entry->nativeName().empty() ? entry->nativeName()
                              : !entry->name().empty() ? entry->name()
                                                       : entry->uniqueName();
    return json{{"name", entry->uniqueName()},
                {"displayName", displayName},
                {"languageCode", entry->languageCode()}};
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void set_current_input_method(const char *im) {
    instance->setCurrentInputMethod(im);
}

EMSCRIPTEN_KEEPALIVE const char *current_input_method() {
    static std::string im;
    im = instance->currentInputMethod();
    return im.c_str();
}

EMSCRIPTEN_KEEPALIVE const char *get_input_methods() {
    static std::string ret;
    auto j = json::array();
    auto &imMgr = instance->inputMethodManager();
    auto group = imMgr.currentGroup();
    for (const auto &im : group.inputMethodList()) {
        auto entry = imMgr.entry(im.name());
        if (!entry)
            continue;
        j.push_back(inputMethodToJson(entry));
    }
    ret = dumpJson(j);
    return ret.c_str();
}

EMSCRIPTEN_KEEPALIVE void set_input_methods(const char *jsonText) {
    auto parsed = parseJson(jsonText);
    if (!parsed || !parsed->is_array()) {
        FCITX_ERROR() << "Invalid input method list JSON";
        return;
    }
    std::vector<std::string> names;
    names.reserve(parsed->size());
    for (const auto &im : *parsed) {
        if (!im.is_string()) {
            FCITX_ERROR() << "Invalid input method entry: " << dumpJson(im);
            return;
        }
        names.push_back(im.get<std::string>());
    }
    auto &imMgr = instance->inputMethodManager();
    auto group = imMgr.currentGroup();
    auto &imList = group.inputMethodList();
    imList.clear();
    for (auto &name : names) {
        imList.emplace_back(std::move(name));
    }
    imMgr.setGroup(group);
    imMgr.save();
}

EMSCRIPTEN_KEEPALIVE const char *get_all_input_methods() {
    static std::string ret;
    auto j = json::array();
    auto &imMgr = instance->inputMethodManager();
    imMgr.foreachEntries([&j](const fcitx::InputMethodEntry &entry) {
        j.push_back(inputMethodToJson(&entry));
        return true;
    });
    ret = dumpJson(j);
    return ret.c_str();
}

EMSCRIPTEN_KEEPALIVE const char *get_language_name(const char *code) {
#ifdef ENABLE_KEYBOARD
    static std::string name;
    auto entry = isoCodes.entry(code);
    if (!entry) {
        return "";
    }
    name = D_(ISO_639_3_DOMAIN, entry->name);
    return name.c_str();
#else
    return "";
#endif
}
}
} // namespace fcitx
