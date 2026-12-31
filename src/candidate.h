#pragma once

#include "json.h"

#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace fcitx {

enum class CandidateIndexMode { Page, All };

struct CandidateContext {
    std::string inputContext;
    uint32_t generation;
};

/// Wire representation of a candidate row.
///
/// Shared by webkeyboard (touch devices) and chromepanel (ChromeOS) so the two
/// frontends stay in sync.
struct Candidate {
    std::string text;
    std::string label;
    std::string comment;
};

inline void to_json(json &j, const Candidate &candidate) {
    j = json{{"label", candidate.label},
             {"text", candidate.text},
             {"comment", candidate.comment}};
}

inline void to_json(json &j, const CandidateAction &action) {
    j = json{{"id", action.id()},
             {"text", action.text()},
             {"checked", action.isChecked()},
             {"checkable", action.isCheckable()},
             {"separator", action.isSeparator()}};
}

CandidateContext beginCandidateUpdate(InputContext *inputContext,
                                      CandidateIndexMode indexMode);
InputContext *candidateInputContext(std::string_view inputContext,
                                    uint32_t generation);
const CandidateWord &candidateAt(const CandidateList &list, int index);

} // namespace fcitx
