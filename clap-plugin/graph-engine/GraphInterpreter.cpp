#include "GraphInterpreter.h"

namespace soemdsp {

namespace {
std::string portKey(const std::string& nodeId, const std::string& port) {
  return nodeId + "." + port;
}
}  // namespace

std::map<std::string, std::unique_ptr<ModuleEvaluator>>& GraphInterpreter::registry() {
  static std::map<std::string, std::unique_ptr<ModuleEvaluator>> instance;
  return instance;
}

void GraphInterpreter::registerModuleType(const std::string& type, std::unique_ptr<ModuleEvaluator> evaluator) {
  registry()[type] = std::move(evaluator);
}

GraphInterpreter::GraphInterpreter(Plan plan, double sampleRate)
    : plan_(std::move(plan)), sampleRate_(sampleRate) {}

double GraphInterpreter::readRuntimePortOutput(const std::string& nodeId, const std::string& port) {
  const std::string key = portKey(nodeId, port);
  auto frameIt = frameValues_.find(key);
  if (frameIt != frameValues_.end()) return frameIt->second;
  auto lastIt = nodeOutputs_.find(key);
  if (lastIt != nodeOutputs_.end()) return lastIt->second;
  return 0.0;
}

double GraphInterpreter::mixInput(const std::string& nodeId, const std::string& port) {
  double sum = 0.0;
  for (const auto& connection : plan_.connections) {
    if (connection.destinationNode == nodeId && connection.destinationPort == port) {
      sum += readRuntimePortOutput(connection.sourceNode, connection.sourcePort);
    }
  }
  // Feedback wires: same summation, just sourced from a node not yet
  // visited this frame -- readRuntimePortOutput's nodeOutputs_ fallback
  // (last sample) makes this correct without any special-casing here,
  // exactly mirroring the JS reference (see file header).
  for (const auto& connection : plan_.feedbackConnections) {
    if (connection.destinationNode == nodeId && connection.destinationPort == port) {
      sum += readRuntimePortOutput(connection.sourceNode, connection.sourcePort);
    }
  }
  return sum;
}

double GraphInterpreter::readEffectiveParameter(const PlanNode& node, const std::string& key, double fallback) {
  double base = fallback;
  auto paramIt = node.params.find(key);
  if (paramIt != node.params.end()) base = paramIt->second;

  double modulation = 0.0;
  for (const auto& mod : plan_.modulations) {
    if (mod.destinationNode == node.id && mod.destinationParam == key) {
      modulation += readRuntimePortOutput(mod.sourceNode, mod.sourcePort);
    }
  }
  for (const auto& mod : plan_.feedbackModulations) {
    if (mod.destinationNode == node.id && mod.destinationParam == key) {
      modulation += readRuntimePortOutput(mod.sourceNode, mod.sourcePort);
    }
  }

  double value = base + modulation;
  auto metaIt = node.paramMeta.find(key);
  if (metaIt != node.paramMeta.end()) {
    const ParamMeta& meta = metaIt->second;
    if (value < meta.min) value = meta.min;
    if (value > meta.max) value = meta.max;
  }
  return value;
}

GraphInterpreter::StereoSample GraphInterpreter::evaluateFrame() {
  frameValues_.clear();

  for (const auto& nodeId : plan_.order) {
    const PlanNode* node = plan_.findNode(nodeId);
    if (!node) continue;

    auto evaluatorIt = registry().find(node->type);
    if (evaluatorIt == registry().end()) {
      // Unregistered module type: contributes silence. See registerModuleType.
      continue;
    }

    std::map<std::string, double> outputs = evaluatorIt->second->evaluate(*node, *this);
    for (const auto& [port, value] : outputs) {
      const std::string key = portKey(nodeId, port);
      frameValues_[key] = value;
      nodeOutputs_[key] = value;
    }
  }

  StereoSample sample;
  const PlanNode* outputNode = plan_.findNode(plan_.outputNode);
  if (outputNode) {
    const double volume = readEffectiveParameter(*outputNode, "volume", 1.0);
    const double mono = mixInput(outputNode->id, "Mono");
    const double left = mixInput(outputNode->id, "Left");
    const double right = mixInput(outputNode->id, "Right");
    sample.left = (mono + left) * volume;
    sample.right = (mono + right) * volume;
  }
  return sample;
}

}  // namespace soemdsp
