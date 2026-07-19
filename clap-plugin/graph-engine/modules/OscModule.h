// Native port of "osc" (public/modules/polyBlep/poly-blep-worklet-evaluator.js,
// polyBlepOscillatorWorkletEvaluate + oscillatorSample's native-handle
// path), calling native_modules/basic_oscillator/basic_oscillator.cpp
// directly (linked in, not WASM -- see basic_oscillator.cpp's plain
// extern "C" functions, already proven to compile natively by
// scripts/build_dsp_proof.ps1).
//
// FIRST PASS SCOPE: only the "Out" port. The JS reference also drives
// five more outputs (Saw/Ramp/Square/Tri/Sine) via extra native-handle
// calls keyed by "{nodeId}:saw" etc. -- same call pattern, different
// waveform argument and handle-map key each time. Left out here
// deliberately to keep this first module port small and reviewable;
// extending to the other five ports is mechanical repetition of
// evaluate()'s existing pattern, not new design.
#pragma once

#include <map>
#include <string>

#include "../GraphInterpreter.h"

namespace soemdsp {

class OscModule : public ModuleEvaluator {
 public:
  std::map<std::string, double> evaluate(const PlanNode& node, GraphInterpreter& ctx) override;

 private:
  struct NodeState {
    int nativeHandle = 0;
    double phase = 0.0;
    double lastReset = 0.0;
  };

  NodeState& stateFor(const std::string& nodeId);

  std::map<std::string, NodeState> states_;
};

}  // namespace soemdsp
