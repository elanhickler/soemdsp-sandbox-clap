#include "PlanLoader.h"

#include "../third_party/nlohmann/json.hpp"

namespace soemdsp {

namespace {

using nlohmann::json;

double numberOr(const json& value, double fallback) {
  return value.is_number() ? value.get<double>() : fallback;
}

std::string stringOr(const json& value, const std::string& fallback) {
  return value.is_string() ? value.get<std::string>() : fallback;
}

ParamMeta parseParamMeta(const json& metaJson) {
  ParamMeta meta;
  meta.min = numberOr(metaJson.value("min", json()), 0.0);
  meta.max = numberOr(metaJson.value("max", json()), 1.0);
  meta.mid = numberOr(metaJson.value("mid", json()), (meta.min + meta.max) * 0.5);
  const json& stepJson = metaJson.value("step", json());
  meta.step = stepJson.is_number() ? stepJson.get<double>() : 0.0;
  meta.nonlinearSlider = metaJson.value("nonlinearSlider", false);
  meta.wraparound = metaJson.value("wraparound", false);
  meta.kind = stringOr(metaJson.value("kind", json()), "");
  return meta;
}

PlanNode parseNode(const json& nodeJson) {
  PlanNode node;
  node.id = nodeJson.value("id", "");
  node.type = nodeJson.value("type", "");

  // First-pass scope: a plan referencing either of these needs an
  // embedded JS engine (codeblock) or nested plugin-hosting
  // infrastructure (clapPlugin) neither of which exists yet -- see
  // Plan.h. Fail loudly at load time rather than silently producing
  // wrong/no audio for that node.
  if (node.type == "codeblock" || node.type == "clapPlugin") {
    throw PlanLoadError(
        "plan node '" + node.id + "' has type '" + node.type +
        "', which the native graph engine does not support yet");
  }

  if (nodeJson.contains("params") && nodeJson["params"].is_object()) {
    for (auto it = nodeJson["params"].begin(); it != nodeJson["params"].end(); ++it) {
      if (it.value().is_number()) {
        node.params[it.key()] = it.value().get<double>();
      }
    }
  }
  if (nodeJson.contains("paramMeta") && nodeJson["paramMeta"].is_object()) {
    for (auto it = nodeJson["paramMeta"].begin(); it != nodeJson["paramMeta"].end(); ++it) {
      node.paramMeta[it.key()] = parseParamMeta(it.value());
    }
  }
  return node;
}

Connection parseConnection(const json& wireJson) {
  Connection connection;
  connection.sourceNode = wireJson.value("sourceNode", "");
  connection.sourcePort = wireJson.value("sourcePort", "");
  connection.destinationNode = wireJson.value("destinationNode", "");
  connection.destinationPort = wireJson.value("destinationPort", "");
  return connection;
}

Modulation parseModulation(const json& wireJson) {
  Modulation modulation;
  modulation.sourceNode = wireJson.value("sourceNode", "");
  modulation.sourcePort = wireJson.value("sourcePort", "");
  modulation.destinationNode = wireJson.value("destinationNode", "");
  modulation.destinationParam = wireJson.value("destinationParam", "");
  return modulation;
}

template <typename T, typename Parser>
std::vector<T> parseArray(const json& planJson, const char* key, Parser parser) {
  std::vector<T> result;
  if (!planJson.contains(key) || !planJson[key].is_array()) return result;
  result.reserve(planJson[key].size());
  for (const auto& entry : planJson[key]) {
    result.push_back(parser(entry));
  }
  return result;
}

}  // namespace

Plan loadPlanFromJson(const std::string& jsonText) {
  json root;
  try {
    root = json::parse(jsonText);
  } catch (const json::parse_error& error) {
    throw PlanLoadError(std::string("invalid plan JSON: ") + error.what());
  }

  Plan plan;
  plan.outputNode = root.value("outputNode", std::string("output"));

  if (root.contains("order") && root["order"].is_array()) {
    for (const auto& id : root["order"]) {
      if (id.is_string()) plan.order.push_back(id.get<std::string>());
    }
  }

  plan.nodes = parseArray<PlanNode>(root, "nodes", parseNode);
  plan.connections = parseArray<Connection>(root, "connections", parseConnection);
  plan.feedbackConnections = parseArray<Connection>(root, "feedbackConnections", parseConnection);
  plan.modulations = parseArray<Modulation>(root, "modulations", parseModulation);
  plan.feedbackModulations = parseArray<Modulation>(root, "feedbackModulations", parseModulation);

  if (plan.order.empty()) {
    throw PlanLoadError("plan has an empty execution order");
  }
  return plan;
}

}  // namespace soemdsp
