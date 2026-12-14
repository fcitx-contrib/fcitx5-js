#pragma once

#include "../src/candidate.h"

#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/candidatelist.h>
#include <fcitx/instance.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace fcitx {

class WebKeyboard final : public VirtualKeyboardUserInterface {
  public:
    WebKeyboard(Instance *instance);
    virtual ~WebKeyboard() = default;

    void reloadConfig() override {}
    const Configuration *getConfig() const override { return nullptr; }
    void setConfig(const RawConfig &config) override {}
    void setSubConfig(const std::string &path,
                      const RawConfig &config) override {}

    Instance *instance() { return instance_; }

    bool available() override { return true; }
    void suspend() override {}
    void resume() override {}
    void update(UserInterfaceComponent component,
                InputContext *inputContext) override;
    bool isVirtualKeyboardVisible() const override { return true; }
    void showVirtualKeyboard() override {}
    void hideVirtualKeyboard() override {}
    void updateStatusArea(InputContext *ic);
    void scroll(std::string_view inputContext, uint32_t generation, int start,
                int count);

  private:
    Instance *instance_;

    void setCandidatesAsync(const CandidateContext &candidateContext,
                            const std::vector<Candidate> &candidates,
                            int highlighted, int scrollState, bool scrollStart,
                            bool scrollEnd, bool hasPrev, bool hasNext,
                            bool hasClientPreedit,
                            const std::span<const CandidateAction> &actions);
    void expand(const CandidateContext &candidateContext);
};

extern WebKeyboard *ui;

class WebKeyboardFactory : public AddonFactory {
  public:
    AddonInstance *create(AddonManager *manager) override {
        return new WebKeyboard(manager->instance());
    }
};
} // namespace fcitx
