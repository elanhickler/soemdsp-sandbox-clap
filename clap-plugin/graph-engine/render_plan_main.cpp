// CLI test harness: loads a plan JSON (exported from soemdsp-sandbox via
// the "Download JSON" button next to "Live Plan (Native Engine)" in the
// Execution Debug panel -- see downloadNodeGraphLivePlanJson,
// public/node-graph-debug-copy.js) and renders it through
// GraphInterpreter to a WAV file. Proves the plan-load -> interpret ->
// real native DSP -> audible-output pipeline actually works end to end,
// before wiring GraphInterpreter into an actual CLAP plugin's process().
//
// Usage: render_plan.exe <plan.json> <output.wav> [durationSeconds]
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>

#include "GraphInterpreter.h"
#include "PlanLoader.h"
#include "WavWriter.h"
#include "modules/OscModule.h"

namespace {
void registerSupportedModuleTypes() {
  // First-pass coverage: enough to prove the pipeline with an audible
  // oscillator. Extend by adding one soemdsp::GraphInterpreter::registerModuleType
  // call per module type -- see modules/OscModule.* for the pattern.
  soemdsp::GraphInterpreter::registerModuleType("osc", std::make_unique<soemdsp::OscModule>());
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <plan.json> <output.wav> [durationSeconds]\n", argv[0]);
    return 1;
  }
  const std::string planPath = argv[1];
  const std::string wavPath = argv[2];
  const double durationSeconds = argc > 3 ? std::stod(argv[3]) : 2.0;
  const double sampleRate = 48000.0;

  std::ifstream planFile(planPath);
  if (!planFile) {
    std::fprintf(stderr, "could not open plan file: %s\n", planPath.c_str());
    return 1;
  }
  std::stringstream buffer;
  buffer << planFile.rdbuf();

  soemdsp::Plan plan;
  try {
    plan = soemdsp::loadPlanFromJson(buffer.str());
  } catch (const soemdsp::PlanLoadError& error) {
    std::fprintf(stderr, "plan load failed: %s\n", error.what());
    return 1;
  }

  registerSupportedModuleTypes();

  soemdsp::GraphInterpreter interpreter(plan, sampleRate);
  const size_t frameCount = static_cast<size_t>(durationSeconds * sampleRate);
  std::vector<float> left(frameCount);
  std::vector<float> right(frameCount);
  for (size_t i = 0; i < frameCount; ++i) {
    const auto sample = interpreter.evaluateFrame();
    left[i] = static_cast<float>(sample.left);
    right[i] = static_cast<float>(sample.right);
  }

  soemdsp::writeStereoWav(wavPath, left, right, sampleRate);
  std::printf(
      "rendered %zu frames (%.2fs) from %zu plan nodes -> %s\n",
      frameCount, durationSeconds, plan.nodes.size(), wavPath.c_str());
  return 0;
}
