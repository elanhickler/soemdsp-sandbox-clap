#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace soemdsp {

// Minimal 16-bit PCM stereo WAV writer -- just enough to sanity-check
// GraphInterpreter output by ear/waveform-viewer. Not a general-purpose
// audio I/O layer.
void writeStereoWav(
    const std::string& path,
    const std::vector<float>& left,
    const std::vector<float>& right,
    double sampleRate);

}  // namespace soemdsp
