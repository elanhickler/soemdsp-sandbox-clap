# Status: PAUSED (2026-07-18)

Native "sandbox becomes a CLAP plugin" work is paused until further
notice, in favor of polishing "sandbox hosts CLAP plugins" (the
already-working direction in the main soemdsp-sandbox repo). Nothing
here is broken or abandoned -- it's a real, verified proof, just not the
current priority.

## What's actually proven (verified, not just built)

- `GraphInterpreter` (this dir) is a native C++ mirror of the browser's
  `evaluateFrame()` (`public/node-live-audio-worklet-core.js` in
  soemdsp-sandbox): double-buffered node outputs (implicit 1-sample
  feedback delay), wire summation, a first-pass modulation model.
- `PlanLoader` parses the exact JSON shape `nodeGraphBuildLivePlan()`
  already produces -- confirmed the plan *compiler* (topological sort)
  never needs porting to C++ at all; only the *interpreter* does.
- One module type (`osc`, `Out` port only) is ported end to end, calling
  the real `native_modules/basic_oscillator/basic_oscillator.cpp` --
  the same file the browser's WASM build uses, unmodified.
- **Verified through a real CLAP host**, not just the CLI harness:
  `soemdsp_graph_engine_proof.cpp` built, installed, discovered by
  `tools/webui-clap-host/webui_clap_host.py`, instantiated, and
  processed through a real offline-render session -- returned audio
  measured at `peak 0.400000006`, `rms 0.282724679` (exact sine
  relationship), `estimated freq 439.45Hz` against a 440Hz test tone.
  This is the load-bearing result: the interpreter produces correct
  audio when a real host calls `process()`, not just when I drive it
  myself.

## What's explicitly NOT built -- this is not a finished feature

- **The live bridge.** `soemdsp_graph_engine_proof.cpp`'s plan is a
  hardcoded JSON string literal baked into the binary. There is no
  connection from the WebView-embedded sandbox UI (already proven
  possible separately, see `soemdsp_sandbox_gui_proof.cpp`) to this
  interpreter. This is the single most important missing piece --
  without it, the plugin can never run a patch a user actually built,
  only the fixed test tone. Needs: WebView2 in-process message passing
  (JS `postMessage` -> native handler) plus a thread-safe swap of the
  running `Plan` (the message arrives on the UI thread; `process()`
  runs on the host's real-time audio thread; they must never see a
  half-updated plan).
- **Module coverage.** 1 of ~119 signal-flow module types ported, 1 of
  that type's ports. See soemdsp-sandbox's `public/native-modules-catalog.json`
  for the 75 module types that already have portable native DSP
  (zero-porting-needed once the interpreter dispatch table covers
  them) vs. the ~45 that are JS-only and need net-new native DSP too.
  Each `modules/*Module.h/.cpp` in this directory is the pattern to
  repeat (see `modules/OscModule.*`).
- **Multi-port I/O.** The plugin declares exactly 1 fixed stereo output,
  0 inputs, 0 MIDI. The eventual goal (8 in / 8 out / 8 MIDI, DAW
  handles interconnects) needs real `clap.audio-ports`/`clap.note-ports`
  extension work plus sandbox-side modules mapping graph nodes to
  specific numbered plugin ports.
- **Patch loading from disk**, as a fallback for when there's no live
  GUI bridge active.
- Known simplifications inside what *is* built -- see the header comment
  in `GraphInterpreter.h`: no parameter smoothing filter yet, modulation
  application is linear-only (JS's exponential-frequency/skew-aware
  round trip isn't ported), "parameter as output port" isn't handled.

## To resume

Read this file, then `GraphInterpreter.h`'s header comment, then
`modules/OscModule.*` as the template for porting the next module type.
`scripts/build_graph_engine_test.ps1` (CLI, renders a plan JSON to WAV)
and `scripts/build_graph_engine_proof.ps1` (installs a real `.clap`) are
both working build entry points -- rerun either after any change to
confirm nothing regressed before adding more.
