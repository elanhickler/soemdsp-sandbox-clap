#pragma once

#include <stdexcept>
#include <string>

#include "Plan.h"

namespace soemdsp {

// Thrown for anything the loader can't/won't turn into a runnable Plan
// (malformed JSON, a codeblock/clapPlugin node -- see Plan.h).
struct PlanLoadError : std::runtime_error {
  explicit PlanLoadError(const std::string& message) : std::runtime_error(message) {}
};

// Parses the JSON text produced by soemdsp-sandbox's
// downloadNodeGraphLivePlanJson() (public/node-graph-debug-copy.js) --
// i.e. nodeGraphBuildLivePlan()'s output, serialized as-is.
Plan loadPlanFromJson(const std::string& jsonText);

}  // namespace soemdsp
