#include "OscModule.h"

#include <cmath>

extern "C" int soemdsp_basic_oscillator_create();
extern "C" double soemdsp_basic_oscillator_sample(int handle, double phase, double phaseIncrement, double waveform);

namespace soemdsp {

namespace {
constexpr double kTwoPi = 6.283185307179586476925286766559;

double wrapValue(double value, double min, double max) {
  const double range = max - min;
  if (range <= 0.0) return min;
  double wrapped = std::fmod(value - min, range);
  if (wrapped < 0.0) wrapped += range;
  return min + wrapped;
}

double phaseRadians(double value) {
  return wrapValue(value, 0.0, 1.0) * kTwoPi;
}
}  // namespace

OscModule::NodeState& OscModule::stateFor(const std::string& nodeId) {
  return states_[nodeId];  // default-constructed on first access
}

std::map<std::string, double> OscModule::evaluate(const PlanNode& node, GraphInterpreter& ctx) {
  NodeState& state = stateFor(node.id);

  const double resetValue = ctx.mixInput(node.id, "Reset");
  const bool resetEdge = state.lastReset <= 0.0 && resetValue > 0.0;
  state.lastReset = resetValue;
  if (resetEdge) state.phase = 0.0;

  const double phaseOffset = phaseRadians(ctx.readEffectiveParameter(node, "phase", 0.0));
  const double frequency = ctx.readEffectiveParameter(node, "frequency", 220.0);
  const double waveform = ctx.readEffectiveParameter(node, "waveform", 0.0);
  const double level = ctx.readEffectiveParameter(node, "level", 1.0);

  const double incrementInput = ctx.mixInput(node.id, "Increment");
  double pitchInput = ctx.mixInput(node.id, "0.1V/Oct");
  if (pitchInput < -1.0) pitchInput = -1.0;
  if (pitchInput > 1.0) pitchInput = 1.0;

  double pitchedFrequency = frequency * std::pow(2.0, pitchInput / 0.1);
  if (pitchedFrequency < 0.0) pitchedFrequency = 0.0;
  const double phaseIncrement = (pitchedFrequency / ctx.sampleRate()) + incrementInput;

  if (state.nativeHandle == 0) {
    state.nativeHandle = soemdsp_basic_oscillator_create();
  }

  double sample = 0.0;
  if (state.nativeHandle != 0) {
    sample = soemdsp_basic_oscillator_sample(
        state.nativeHandle,
        state.phase + phaseOffset,
        phaseIncrement,
        std::round(waveform));
  }
  const double out = sample * level;

  state.phase = wrapValue(state.phase + kTwoPi * phaseIncrement, 0.0, kTwoPi);

  return {{"Out", out}};
}

}  // namespace soemdsp
