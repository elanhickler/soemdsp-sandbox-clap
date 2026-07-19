// Portable, JSON-loadable graph plan structures. Mirrors the shape
// nodeGraphBuildLivePlan() produces in soemdsp-sandbox
// (public/node-graph-live-plan-runtime.js) -- the same flattened,
// closure-free plan already sent to the browser's AudioWorklet
// (see setPlan in public/node-live-audio-worklet-core.js). This struct
// tree is the native mirror of that JSON shape, loaded once (patch-edit
// time, not real-time) by PlanLoader.
//
// Deliberately NOT ported here (first pass -- see graph-engine/README.md
// once written): the codeblock (arbitrary per-sample JS) and clapPlugin
// (nested plugin hosting) node types. A plan referencing either is
// rejected by the loader for now rather than silently misbehaving.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace soemdsp {

struct ParamMeta {
  double min = 0.0;
  double max = 1.0;
  double mid = 0.5;
  double step = 0.0;  // 0 == "any" (continuous)
  bool nonlinearSlider = false;
  bool wraparound = false;
  std::string kind;  // "decimal", "frequency", "phase", ...
};

struct PlanNode {
  std::string id;
  std::string type;
  std::map<std::string, double> params;
  std::map<std::string, ParamMeta> paramMeta;
};

// connections[]: {sourceNode, sourcePort, destinationNode, destinationPort}
struct Connection {
  std::string sourceNode;
  std::string sourcePort;
  std::string destinationNode;
  std::string destinationPort;
};

// modulations[]: {sourceNode, sourcePort, destinationNode, destinationParam}
struct Modulation {
  std::string sourceNode;
  std::string sourcePort;
  std::string destinationNode;
  std::string destinationParam;
};

struct Plan {
  std::vector<std::string> order;         // topological execution order (node ids)
  std::vector<PlanNode> nodes;
  std::vector<Connection> connections;
  std::vector<Connection> feedbackConnections;
  std::vector<Modulation> modulations;
  std::vector<Modulation> feedbackModulations;
  std::string outputNode;                 // usually "output"

  const PlanNode* findNode(const std::string& id) const {
    for (const auto& node : nodes) {
      if (node.id == id) return &node;
    }
    return nullptr;
  }
};

}  // namespace soemdsp
