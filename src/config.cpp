#include "fcitx.h"
#include "json.h"
#include <emscripten.h>
#include <fcitx-config/configuration.h>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/stringutils.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputmethodentry.h>
#include <fcitx/inputmethodmanager.h>

#include <string>
#include <tuple>

namespace fcitx {
constexpr char globalConfigPath[] = "fcitx://config/global";
constexpr char addonConfigPrefix[] = "fcitx://config/addon/";
constexpr char imConfigPrefix[] = "fcitx://config/inputmethod/";

using namespace std::literals::string_literals;

static json &locateSpecNode(json &j, const std::string &group,
                            const std::string &option);
static json configValueToJson(const RawConfig &config);
static json configSpecToJson(const RawConfig &config);
static json configSpecToJson(const Configuration &config);
static void mergeSpecAndValue(json &specJson, const json &valueJson);
static RawConfig jsonToRawConfig(const json &j);
static void fillRawConfigValues(const json &j, RawConfig &config);
static std::tuple<std::string, std::string>
parseAddonUri(const std::string &uri);
static json getConfig(const std::string &uri);

static json getConfig(const std::string &uri) {
    FCITX_DEBUG() << "getConfig " << uri;
    if (uri == globalConfigPath) {
        auto &config = instance->globalConfig().config();
        return configToJson(config);
    } else if (uri.starts_with(addonConfigPrefix)) {
        auto [addonName, subPath] = parseAddonUri(uri);
        auto *addonInfo = instance->addonManager().addonInfo(addonName);
        if (!addonInfo) {
            return json{
                {"ERROR", "Addon \""s + addonName + "\" does not exist"}};
        } else if (!addonInfo->isConfigurable()) {
            return json{
                {"ERROR", "Addon \""s + addonName + "\" is not configurable"}};
        }
        auto *addon = instance->addonManager().addon(addonName, true);
        if (!addon) {
            return json{{"ERROR", "Failed to get config for addon \""s +
                                      addonName + "\""}};
        }
        auto *config =
            subPath.empty() ? addon->getConfig() : addon->getSubConfig(subPath);
        if (!config) {
            return json{{"ERROR", "Failed to get config for addon \""s +
                                      addonName + "\""}};
        }
        return configToJson(*config);
    } else if (uri.starts_with(imConfigPrefix)) {
        auto imName = uri.substr(sizeof(imConfigPrefix) - 1);
        auto *entry = instance->inputMethodManager().entry(imName);
        if (!entry) {
            return json{
                {"ERROR", "Input method \""s + imName + "\" doesn't exist"}};
        }
        if (!entry->isConfigurable()) {
            return json{{"ERROR", "Input method \""s + imName +
                                      "\" is not configurable"}};
        }
        auto *engine = instance->inputMethodEngine(imName);
        if (!engine) {
            return json{{"ERROR", "Failed to get engine for input method \""s +
                                      imName + "\""}};
        }
        auto *config = engine->getConfigForInputMethod(*entry);
        if (!config) {
            return json{{"ERROR", "Failed to get config for input method \""s +
                                      imName + "\""}};
        }
        return configToJson(*config);
    } else {
        return json{{"ERROR", "Bad config URI \""s + uri + "\""}};
    }
}

extern "C" {
EMSCRIPTEN_KEEPALIVE const char *get_config(const char *uri) {
    static std::string ret;
    ret = dumpJson(getConfig(std::string(uri)));
    return ret.c_str();
}

EMSCRIPTEN_KEEPALIVE bool set_config(const char *uri_, const char *json_) {
    FCITX_DEBUG() << "setConfig " << uri_;
    auto parsed = parseJson(json_);
    if (!parsed || !parsed->is_object()) {
        FCITX_ERROR() << "Invalid JSON for config URI " << uri_;
        return false;
    }
    auto config = jsonToRawConfig(*parsed);
    auto uri = std::string(uri_);
    if (uri == globalConfigPath) {
        auto &gc = instance->globalConfig();
        gc.load(config, true);
        if (gc.safeSave()) {
            instance->reloadConfig();
            return true;
        } else {
            return false;
        }
    } else if (uri.starts_with(addonConfigPrefix)) {
        auto [addonName, subPath] = parseAddonUri(uri);
        auto *addon = instance->addonManager().addon(addonName, true);
        if (addon) {
            FCITX_DEBUG() << "Saving addon config to: " << uri;
            if (subPath.empty()) {
                addon->setConfig(config);
            } else {
                addon->setSubConfig(subPath, config);
            }
            return true;
        } else {
            FCITX_ERROR() << "Failed to get addon";
            return false;
        }
    } else if (uri.starts_with(imConfigPrefix)) {
        auto im = uri.substr(sizeof(imConfigPrefix) - 1);
        const auto *entry = instance->inputMethodManager().entry(im);
        auto *engine = instance->inputMethodEngine(im);
        if (entry && engine) {
            FCITX_DEBUG() << "Saving input method config to: " << uri;
            engine->setConfigForInputMethod(*entry, config);
            return true;
        } else {
            FCITX_ERROR() << "Failed to get input method";
            return false;
        }
    } else {
        return false;
    }
}

static const char *addonCategoryName[] = {"Input Method", "Frontend", "Loader",
                                          "Module", "UI"};

EMSCRIPTEN_KEEPALIVE const char *get_addons() noexcept {
    static std::string ret;
    auto j = json::array();
    for (auto category :
         {fcitx::AddonCategory::Frontend, fcitx::AddonCategory::Loader,
          fcitx::AddonCategory::Module}) {
        auto addons = json::array();
        auto names = instance->addonManager().addonNames(category);
        for (const auto &name : names) {
            const auto *info = instance->addonManager().addonInfo(name);
            if (!info || !info->isConfigurable()) {
                continue;
            }
            addons.push_back(json{{"id", info->uniqueName()},
                                  {"name", info->name().match()},
                                  {"comment", info->comment().match()}});
        }
        if (!addons.empty()) {
            j.push_back(json{{"id", category},
                             {"name", addonCategoryName[(int)category]},
                             {"addons", addons}});
        }
    }
    ret = dumpJson(j);
    return ret.c_str();
}
}

static void fillRawConfigValues(const json &j, RawConfig &config) {
    if (j.is_string()) {
        config = j.get<std::string>();
        return;
    }
    if (j.is_object()) {
        for (const auto &[key, subJson] : j.items()) {
            auto subConfig = config.get(key, true);
            fillRawConfigValues(subJson, *subConfig);
        }
        return;
    }
    FCITX_FATAL() << "Unknown value json: " << dumpJson(j);
}

static RawConfig jsonToRawConfig(const json &j) {
    RawConfig config;
    fillRawConfigValues(j, config);
    return config;
}

static json &locateSpecNode(json &j, const std::string &groupPath,
                            const std::string &option) {
    auto paths = stringutils::split(groupPath, "$");
    paths.pop_back(); // remove type
    paths.push_back(option);
    json *cur = &j;
    for (const auto &part : paths) {
        if (!cur->contains("Children")) {
            (*cur)["Children"] = json::array();
        }
        auto &children = (*cur)["Children"];
        bool exist = false;
        for (auto &child : children) {
            if (child["Option"] == part) {
                exist = true;
                cur = &child;
                break;
            }
        }
        if (!exist) {
            cur = &children.emplace_back(json::object());
        }
    }
    return *cur;
}

static json configValueToJson(const RawConfig &config) {
    if (!config.hasSubItems()) {
        return json(config.value());
    }
    auto j = json::object();
    for (const auto &subItem : config.subItems()) {
        auto subConfig = config.get(subItem);
        j.emplace(subItem, configValueToJson(*subConfig));
    }
    return j;
}

json configValueToJson(const Configuration &config) {
    RawConfig raw;
    config.save(raw);
    return configValueToJson(raw);
}

static json configSpecToJson(const RawConfig &config) {
    // first level  -> Path1$Path2$...$Path_n$ConfigType
    // second level -> OptionName
    json spec;
    const auto &groups = config.subItems();
    for (const auto &group : groups) {
        auto groupConfig = config.get(group);
        const auto &options = groupConfig->subItems();
        for (const auto &option : options) {
            auto optionConfig = groupConfig->get(option);
            json &optSpec = locateSpecNode(spec, group, option);
            optSpec["Option"] = option;
            optionConfig->visitSubItems(
                [&](const RawConfig &config, const std::string &path) {
                    optSpec[path] = configValueToJson(config);
                    return true;
                });
        }
    }
    return spec;
}

static void mergeSpecAndValue(json &specJson, const json &valueJson) {
    if (specJson.contains("Type")) {
        specJson["Value"] = valueJson;
    }
    // operator[] is intentional: it gives leaf options the "Children": null the
    // config UI expects and normalizes an empty root to an object.
    for (auto &child : specJson["Children"]) {
        const auto value = valueJson.find(child["Option"]);
        if (value != valueJson.end()) {
            mergeSpecAndValue(child, *value);
        }
    }
}

static json configSpecToJson(const Configuration &config) {
    RawConfig rawDesc;
    config.dumpDescription(rawDesc);
    return configSpecToJson(rawDesc);
}

json configToJson(const Configuration &config) {
    // specJson contains config definitions
    auto specJson = configSpecToJson(config);
    // valueJson contains actual values that user could change
    auto valueJson = configValueToJson(config);
    mergeSpecAndValue(specJson, valueJson);
    return specJson;
}

static std::tuple<std::string, std::string>
parseAddonUri(const std::string &uri) {
    auto addon = uri.substr(sizeof(addonConfigPrefix) - 1);
    auto pos = addon.find('/');
    if (pos == std::string::npos) {
        return {addon, ""};
    } else {
        return {addon.substr(0, pos), addon.substr(pos + 1)};
    }
}
} // namespace fcitx
