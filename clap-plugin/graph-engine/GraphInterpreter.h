// Native mirror of evaluateFrame() in
// soemdsp-sandbox/public/node-live-audio-worklet-core.js. Walks a
// pre-compiled Plan (see Plan.h/PlanLoader.h) sample by sample.
//
// KNOWN SIMPLIFICATIONS vs. the JS reference, first pass only:
//  - No per-parameter smoothing filter (JS: readSmoothedParameter). Raw
//    param values are used directly.
//  - Modulation application is a plain linear sum (base + sum of
//    modulation sources), NOT ported: JS's normalize/skew-exponent round
//    trip (parameterValueToNormalizedSignal/normalizedSignalToParameterValue)
//    or the frequency-parameter exponential/octave special case in
//    applyParameterModulation. A plan with no modulation wires is
//    unaffected by this; one that uses them will NOT match JS output yet.
//  - "Parameter as output port" (a control's own smoothed value readable
//    as one of its output ports, JS: parameterOutputExists) isn't
//    implemented -- mixInput only reads genuine module outputs.
// All three are flagged TODOs, not silent bugs -- fix before trusting
// parity on any patch that uses smoothing, deep modulation, or that
// pattern.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Plan.h"

namespace soemdsp {

// One module type's real-time behavior. Persistent per-node state (a
// phase accumulator, a native DSP handle, ...) belongs in the
// implementing subclass, keyed by PlanNode::id -- mirrors how each JS
// worklet evaluator keeps its own per-nodeId Maps (this.phases,
// this.basicOscillatorNativeHandles, etc.) rather than the interpreter
// owning it centrally.
class ModuleEvaluator {
 public:
  virtual ~ModuleEvaluator() = default;

  // ctx: the owning GraphInterpreter, for mixInput/readEffectiveParameter
  // callbacks and sampleRate. Returns this node's output ports for this
  // sample (e.g. {"Out": 0.42}); multi-output nodes (oscillators, etc.)
  // return every port they declare, whether or not anything downstream
  // reads it this frame.
  virtual std::map<std::string, double> evaluate(
      const PlanNode& node, class GraphInterpreter& ctx) = 0;
};

// GraphInterpreter owns one running instance of a compiled Plan --
// equivalent to one AudioWorkletProcessor instance in the browser.
class GraphInterpreter {
 public:
  GraphInterpreter(Plan plan, double sampleRate);

  // Runs exactly one sample. Returns the "output" node's Left/Right mix
  // (see mixSpeakerOutput at the bottom of evaluateFrame in the JS
  // reference) -- the only thing a CLAP process() callback or a WAV
  // renderer ultimately needs per sample.
  struct StereoSample {
    double left = 0.0;
    double right = 0.0;
  };
  StereoSample evaluateFrame();

  // Sums every active connection feeding (nodeId, port), reading each
  // source's already-computed-this-frame output where available,
  // otherwise its last-frame output (this is what gives feedback wires
  // their implicit 1-sample delay -- see the double buffer below).
  // Callable by ModuleEvaluator::evaluate implementations.
  double mixInput(const std::string& nodeId, const std::string& port);

  // Base parameter value plus modulation (see KNOWN SIMPLIFICATIONS
  // above -- linear sum only, no smoothing, no exponential/skew special
  // cases yet).
  double readEffectiveParameter(const PlanNode& node, const std::string& key, double fallback);

  double sampleRate() const { return sampleRate_; }

  // Registers a module type's evaluator. Call once at startup per type
  // this build supports; a plan node whose type has no registered
  // evaluator is skipped (writes 0.0 on every port) rather than crashing
  // the whole render -- matches the JS reference's "unknown type" being
  // effectively a silent node.
  static void registerModuleType(const std::string& type, std::unique_ptr<ModuleEvaluator> evaluator);

 private:
  double readRuntimePortOutput(const std::string& nodeId, const std::string& port);

  Plan plan_;
  double sampleRate_;

  // this-frame vs. last-frame node outputs, keyed by "nodeId.port".
  // Mirrors evaluateFrame's frameValues (Map, cleared every sample) vs.
  // this.nodeOutputs (Map, persists across samples) in the JS reference.
  std::map<std::string, double> frameValues_;
  std::map<std::string, double> nodeOutputs_;

  static std::map<std::string, std::unique_ptr<ModuleEvaluator>>& registry();
};

}  // namespace soemdsp
