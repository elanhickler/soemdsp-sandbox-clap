// Fifth proof-of-load plugin. Proves the thing render_plan.exe (the CLI
// harness in graph-engine/) couldn't: does GraphInterpreter -- the
// native mirror of the browser's evaluateFrame() -- produce correct
// audio when actually called from a real CLAP host's process() callback
// on its real-time audio thread, not just from a standalone offline CLI
// loop.
//
// Deliberately narrow scope, same spirit as soemdsp_dsp_proof.cpp: the
// plan is a single hardcoded oscillator->output patch, embedded as a
// JSON string literal right here rather than loaded from a filesystem
// path (soemdsp_sandbox_gui_proof.cpp's hardcoded-absolute-path problem
// -- see its file header -- is exactly what this sidesteps; there's
// nothing here to point at the wrong machine). Getting the *live*
// plan -- whatever the user is actually editing in the embedded sandbox
// UI -- from the WebView side into this process() callback is a
// separate, substantially bigger problem (thread-safe hand-off between
// the WebView2 message-delivery thread and the audio thread) and is not
// attempted here.

#include <clap/clap.h>
#include <cstring>
#include <memory>
#include <string>

#include "graph-engine/GraphInterpreter.h"
#include "graph-engine/PlanLoader.h"
#include "graph-engine/modules/OscModule.h"

namespace {

// Same shape nodeGraphBuildLivePlan() (soemdsp-sandbox) produces --
// see graph-engine/test-fixtures/sine-to-output.json, which this mirrors.
constexpr char kEmbeddedPlanJson[] = R"JSON(
{
  "order": ["osc-1", "output"],
  "outputNode": "output",
  "nodes": [
    { "id": "osc-1", "type": "osc", "params": { "frequency": 440, "waveform": 4, "phase": 0, "level": 0.5 }, "paramMeta": {} },
    { "id": "output", "type": "output", "params": { "volume": 0.8 }, "paramMeta": {} }
  ],
  "connections": [
    { "sourceNode": "osc-1", "sourcePort": "Out", "destinationNode": "output", "destinationPort": "Left" },
    { "sourceNode": "osc-1", "sourcePort": "Out", "destinationNode": "output", "destinationPort": "Right" }
  ],
  "feedbackConnections": [],
  "modulations": [],
  "feedbackModulations": []
}
)JSON";

bool gModuleTypesRegistered = false;
void registerModuleTypesOnce() {
  if (gModuleTypesRegistered) return;
  soemdsp::GraphInterpreter::registerModuleType("osc", std::make_unique<soemdsp::OscModule>());
  gModuleTypesRegistered = true;
}

struct PluginState {
  const clap_host_t *host = nullptr;
  soemdsp::Plan plan;
  std::unique_ptr<soemdsp::GraphInterpreter> interpreter;
};

// --- clap_plugin_audio_ports (same shape as every prior proof) -------------

uint32_t AudioPortsCount(const clap_plugin_t *, bool isInput) {
  return isInput ? 0 : 1;
}

bool AudioPortsGet(const clap_plugin_t *, uint32_t index, bool isInput,
                    clap_audio_port_info_t *info) {
  if (isInput || index != 0) {
    return false;
  }
  info->id = 0;
  std::strncpy(info->name, "Output", sizeof(info->name) - 1);
  info->name[sizeof(info->name) - 1] = '\0';
  info->flags = CLAP_AUDIO_PORT_IS_MAIN;
  info->channel_count = 2;
  info->port_type = CLAP_PORT_STEREO;
  info->in_place_pair = CLAP_INVALID_ID;
  return true;
}

const clap_plugin_audio_ports_t kAudioPortsExtension = {
    AudioPortsCount,
    AudioPortsGet,
};

// --- clap_plugin -------------------------------------------------------------

bool PluginInit(const clap_plugin_t *plugin) {
  registerModuleTypesOnce();
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  try {
    state->plan = soemdsp::loadPlanFromJson(kEmbeddedPlanJson);
  } catch (const soemdsp::PlanLoadError &) {
    return false;
  }
  return true;
}

void PluginDestroy(const clap_plugin_t *plugin) {
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  delete state;
  delete plugin;
}

bool PluginActivate(const clap_plugin_t *plugin, double sampleRate, uint32_t,
                     uint32_t) {
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  // GraphInterpreter is constructed here, not in PluginInit, because the
  // real sample rate isn't known until activate() -- matches
  // soemdsp_dsp_proof.cpp's PluginActivate, which sets state->sampleRate
  // at the same point for the same reason.
  state->interpreter = std::make_unique<soemdsp::GraphInterpreter>(
      state->plan, sampleRate > 0 ? sampleRate : 44100.0);
  return true;
}

void PluginDeactivate(const clap_plugin_t *plugin) {
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  state->interpreter.reset();
}
bool PluginStartProcessing(const clap_plugin_t *) { return true; }
void PluginStopProcessing(const clap_plugin_t *) {}

void PluginReset(const clap_plugin_t *plugin) {
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  if (state->interpreter) {
    // Cheapest correct "reset" available today: rebuild the interpreter
    // (fresh node/state maps) at the same sample rate rather than
    // re-running activate(). GraphInterpreter doesn't expose a
    // rate-preserving reset() of its own yet.
    state->interpreter = std::make_unique<soemdsp::GraphInterpreter>(
        state->plan, state->interpreter->sampleRate());
  }
}

clap_process_status PluginProcess(const clap_plugin_t *plugin,
                                   const clap_process_t *process) {
  auto *state = static_cast<PluginState *>(plugin->plugin_data);
  if (process->audio_outputs_count < 1 || !state->interpreter) {
    return CLAP_PROCESS_CONTINUE;
  }
  clap_audio_buffer_t &out = process->audio_outputs[0];

  for (uint32_t frame = 0; frame < process->frames_count; ++frame) {
    const auto sample = state->interpreter->evaluateFrame();
    if (out.channel_count > 0) {
      out.data32[0][frame] = static_cast<float>(sample.left);
    }
    if (out.channel_count > 1) {
      out.data32[1][frame] = static_cast<float>(sample.right);
    }
  }
  return CLAP_PROCESS_CONTINUE;
}

const void *PluginGetExtension(const clap_plugin_t *, const char *id) {
  if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) {
    return &kAudioPortsExtension;
  }
  return nullptr;
}

void PluginOnMainThread(const clap_plugin_t *) {}

// --- clap_plugin_descriptor --------------------------------------------------

const char *kFeatures[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT,
                            CLAP_PLUGIN_FEATURE_SYNTHESIZER, nullptr};

const clap_plugin_descriptor_t kDescriptor = {
    CLAP_VERSION,
    "com.soundemote.soemdsp-graph-engine-proof",
    "soemdsp Graph Engine Proof",
    "Soundemote",
    "https://soundemote.io",
    "",
    "",
    "0.0.1",
    "Proof that GraphInterpreter (the native mirror of the browser's "
    "evaluateFrame graph engine) produces correct audio when called from "
    "a real CLAP host's process() callback, not just an offline CLI "
    "render.",
    kFeatures,
};

}  // namespace

// --- clap_plugin_factory ------------------------------------------------------

namespace {

uint32_t FactoryGetPluginCount(const clap_plugin_factory_t *) { return 1; }

const clap_plugin_descriptor_t *FactoryGetPluginDescriptor(
    const clap_plugin_factory_t *, uint32_t index) {
  return index == 0 ? &kDescriptor : nullptr;
}

const clap_plugin_t *FactoryCreatePlugin(const clap_plugin_factory_t *,
                                          const clap_host_t *host,
                                          const char *pluginId) {
  if (std::strcmp(pluginId, kDescriptor.id) != 0) {
    return nullptr;
  }
  auto *plugin = new clap_plugin_t{};
  auto *state = new PluginState{};
  state->host = host;
  plugin->desc = &kDescriptor;
  plugin->plugin_data = state;
  plugin->init = PluginInit;
  plugin->destroy = PluginDestroy;
  plugin->activate = PluginActivate;
  plugin->deactivate = PluginDeactivate;
  plugin->start_processing = PluginStartProcessing;
  plugin->stop_processing = PluginStopProcessing;
  plugin->reset = PluginReset;
  plugin->process = PluginProcess;
  plugin->get_extension = PluginGetExtension;
  plugin->on_main_thread = PluginOnMainThread;
  return plugin;
}

const clap_plugin_factory_t kFactory = {
    FactoryGetPluginCount,
    FactoryGetPluginDescriptor,
    FactoryCreatePlugin,
};

bool EntryInit(const char *) { return true; }
void EntryDeinit() {}

const void *EntryGetFactory(const char *factoryId) {
  if (std::strcmp(factoryId, CLAP_PLUGIN_FACTORY_ID) == 0) {
    return &kFactory;
  }
  return nullptr;
}

}  // namespace

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION,
    EntryInit,
    EntryDeinit,
    EntryGetFactory,
};
