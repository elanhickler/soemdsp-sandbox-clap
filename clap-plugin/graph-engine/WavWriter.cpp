#include "WavWriter.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace soemdsp {

namespace {
void writeU32(std::FILE* file, uint32_t value) { std::fwrite(&value, sizeof(value), 1, file); }
void writeU16(std::FILE* file, uint16_t value) { std::fwrite(&value, sizeof(value), 1, file); }

int16_t floatToInt16(float value) {
  float clamped = std::max(-1.0f, std::min(1.0f, value));
  return static_cast<int16_t>(clamped * 32767.0f);
}
}  // namespace

void writeStereoWav(
    const std::string& path,
    const std::vector<float>& left,
    const std::vector<float>& right,
    double sampleRate) {
  const size_t frameCount = std::min(left.size(), right.size());
  const uint16_t channels = 2;
  const uint16_t bitsPerSample = 16;
  const uint32_t byteRate = static_cast<uint32_t>(sampleRate) * channels * (bitsPerSample / 8);
  const uint16_t blockAlign = channels * (bitsPerSample / 8);
  const uint32_t dataSize = static_cast<uint32_t>(frameCount) * blockAlign;

  std::FILE* file = std::fopen(path.c_str(), "wb");
  if (!file) {
    throw std::runtime_error("could not open " + path + " for writing");
  }

  std::fwrite("RIFF", 1, 4, file);
  writeU32(file, 36 + dataSize);
  std::fwrite("WAVE", 1, 4, file);

  std::fwrite("fmt ", 1, 4, file);
  writeU32(file, 16);           // PCM fmt chunk size
  writeU16(file, 1);            // PCM format tag
  writeU16(file, channels);
  writeU32(file, static_cast<uint32_t>(sampleRate));
  writeU32(file, byteRate);
  writeU16(file, blockAlign);
  writeU16(file, bitsPerSample);

  std::fwrite("data", 1, 4, file);
  writeU32(file, dataSize);
  for (size_t i = 0; i < frameCount; ++i) {
    const int16_t l = floatToInt16(left[i]);
    const int16_t r = floatToInt16(right[i]);
    std::fwrite(&l, sizeof(l), 1, file);
    std::fwrite(&r, sizeof(r), 1, file);
  }

  std::fclose(file);
}

}  // namespace soemdsp
