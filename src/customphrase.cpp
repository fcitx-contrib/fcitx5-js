#include "json.h"
#include <dlfcn.h>
#include <emscripten.h>
#include <fcitx-utils/log.h>

#include <cstdlib>
#include <string>
#include <vector>

typedef void *(*CustomPhraseCreate)();
typedef void (*CustomPhraseDestroy)(void *);
typedef void (*CustomPhraseLoad)(void *, const char *);
typedef void (*CustomPhraseSave)(void *, const char *);
typedef void (*CustomPhraseAdd)(void *, const char *, const char *, int);
typedef void (*CustomPhraseForeach)(
    void *, void (*)(const char *, const char *, int, void *), void *);

namespace {

struct CustomPhrase {
    std::string keyword;
    std::string phrase;
    int order;
    bool enabled;
};

void to_json(fcitx::json &j, const CustomPhrase &phrase) {
    j = fcitx::json{{"keyword", phrase.keyword},
                    {"phrase", phrase.phrase},
                    {"order", phrase.order},
                    {"enabled", phrase.enabled}};
}

void from_json(const fcitx::json &j, CustomPhrase &phrase) {
    j.at("keyword").get_to(phrase.keyword);
    j.at("phrase").get_to(phrase.phrase);
    j.at("order").get_to(phrase.order);
    j.at("enabled").get_to(phrase.enabled);
}

} // namespace

extern "C" {

static void customphrase_foreach_callback(const char *key, const char *value,
                                          int order, void *userData) {
    auto *phrases = static_cast<fcitx::json *>(userData);
    phrases->push_back(CustomPhrase{key, value, std::abs(order), order > 0});
}

EMSCRIPTEN_KEEPALIVE const char *customphrase_get(const char *path) {
    static std::string ret;
    auto j = fcitx::json::array();

    auto create = reinterpret_cast<CustomPhraseCreate>(
        dlsym(RTLD_DEFAULT, "customphrase_create"));
    auto load = reinterpret_cast<CustomPhraseLoad>(
        dlsym(RTLD_DEFAULT, "customphrase_load"));
    auto foreach = reinterpret_cast<CustomPhraseForeach>(
        dlsym(RTLD_DEFAULT, "customphrase_foreach"));
    auto destroy = reinterpret_cast<CustomPhraseDestroy>(
        dlsym(RTLD_DEFAULT, "customphrase_destroy"));

    if (create != nullptr && load != nullptr && foreach != nullptr &&
        destroy != nullptr) {
        void *dict = create();
        load(dict, path);
        foreach (dict, customphrase_foreach_callback, &j)
            ;
        destroy(dict);
    }

    ret = fcitx::dumpJson(j);
    return ret.c_str();
}

EMSCRIPTEN_KEEPALIVE void customphrase_set(const char *path,
                                           const char *jsonText) {
    auto create = reinterpret_cast<CustomPhraseCreate>(
        dlsym(RTLD_DEFAULT, "customphrase_create"));
    auto add = reinterpret_cast<CustomPhraseAdd>(
        dlsym(RTLD_DEFAULT, "customphrase_add"));
    auto save = reinterpret_cast<CustomPhraseSave>(
        dlsym(RTLD_DEFAULT, "customphrase_save"));
    auto destroy = reinterpret_cast<CustomPhraseDestroy>(
        dlsym(RTLD_DEFAULT, "customphrase_destroy"));

    if (create == nullptr || add == nullptr || save == nullptr ||
        destroy == nullptr) {
        return;
    }

    auto parsed = fcitx::parseJson(jsonText);
    if (!parsed || !parsed->is_array()) {
        FCITX_ERROR() << "Invalid custom phrase JSON";
        return;
    }
    std::vector<CustomPhrase> phrases;
    try {
        phrases = parsed->get<std::vector<CustomPhrase>>();
    } catch (const fcitx::json::exception &e) {
        FCITX_ERROR() << "Invalid custom phrase JSON: " << e.what();
        return;
    }

    void *dict = create();
    for (const auto &phrase : phrases) {
        int order = phrase.enabled ? phrase.order : -phrase.order;
        add(dict, phrase.keyword.c_str(), phrase.phrase.c_str(), order);
    }
    save(dict, path);
    destroy(dict);
}
}
