// Isolated SignalHub MIDI adapter for Behringer KICK (0700-AAM)
// SPDX-License-Identifier: AGPL-3.0-or-later
// Zero upstream dependencies: include alongside signalhub_kick_rig.h inside signalhub/
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "signalhub_kick_rig.h"

namespace signalhub::kick::adapter {

struct RigState {
  uint16_t bpm = kDefaultBpm;
  uint8_t sequenceLength = kSequenceLength;
  uint8_t swingPct = kSwingPct;
  uint8_t midiChannel = kMidiChannel;
  bool writeArmed = !kWriteDefaultOff; // Safe default: false (Write OFF)
  PadMode padMode = kDefaultPadMode;
  TouchStripRole touchStripRole = kTouchStripRole;
};

struct ValidationResult {
  bool ok = true;
  const char* error = "";
};

inline constexpr std::size_t activeStepCount() noexcept {
  std::size_t count = 0;
  for (const auto& step : kInitialSteps) {
    if (step.active) ++count;
  }
  return count;
}

// Unipolar 0..+5V / 0..+10V -> [0.0..1.0]; Bipolar -5..+5V -> [-1.0..1.0]
inline uint8_t scaleCvInputToCc(float normalizedVolts, int8_t attenuationPct) noexcept {
  const float clampedVolts = std::clamp(normalizedVolts, -1.0f, 1.0f);
  const float scaled = std::clamp(clampedVolts * (static_cast<float>(attenuationPct) / 100.0f), -1.0f, 1.0f);
  const float normalizedCc = (scaled + 1.0f) * 0.5f * 127.0f;
  return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(normalizedCc)), 0, 127));
}

// Suppresses duplicate Note On/Off events arriving from USB mirror ports within kMirrorDedupWindowMs (60ms)
class MirrorDedupGuard {
 public:
  bool shouldDrop(uint8_t status, uint8_t data1, uint8_t data2, uint64_t timestampMs) noexcept {
    const uint8_t msgType = status & 0xF0;
    const bool isNoteEvent = (msgType == 0x80 || msgType == 0x90);
    if (!isNoteEvent) return false;

    for (auto& entry : entries_) {
      if (entry.valid &&
          entry.status == status &&
          entry.data1 == data1 &&
          entry.data2 == data2 &&
          timestampMs >= entry.timestampMs &&
          (timestampMs - entry.timestampMs) <= kMirrorDedupWindowMs) {
        return true;
      }
    }

    entries_[writeIndex_] = {true, status, data1, data2, timestampMs};
    writeIndex_ = (writeIndex_ + 1) % entries_.size();
    return false;
  }

  void reset() noexcept {
    for (auto& entry : entries_) entry.valid = false;
    writeIndex_ = 0;
  }

 private:
  struct Entry {
    bool valid = false;
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
    uint64_t timestampMs = 0;
  };

  std::array<Entry, 32> entries_{};
  std::size_t writeIndex_ = 0;
};

inline constexpr ValidationResult validateRig(const RigState& state) noexcept {
  if (state.bpm < 20 || state.bpm > 300) {
    return {false, "BPM out of supported range (20..300)."};
  }
  if (state.sequenceLength == 0 || state.sequenceLength > 128) {
    return {false, "Sequence length out of supported range (1..128)."};
  }
  if (kRigSnapshotId[0] == '\0') {
    return {false, "Missing kRigSnapshotId stamp."};
  }
  if (activeStepCount() != kActiveStepCount) {
    return {false, "activeStepCount() does not match kActiveStepCount."};
  }
  if (kInitialSteps.size() != state.sequenceLength) {
    return {false, "kInitialSteps size does not match sequenceLength."};
  }
  if (state.midiChannel < 1 || state.midiChannel > 16) {
    return {false, "MIDI channel out of range (1..16)."};
  }
  if (kKnobBindings.size() != 4) {
    return {false, "Expected exactly 4 rotary knob bindings."};
  }
  if (kCvGateJacks.size() != 4) {
    return {false, "Expected exactly 4 CV/Gate outputs."};
  }
  if (kCvInputs.size() != 8) {
    return {false, "Expected exactly 8 CV inputs."};
  }
  for (const auto& k : kKnobBindings) {
    if (k.ccNumber > 127) {
      return {false, "Knob CC number out of range (0..127)."};
    }
  }
  for (const auto& c : kCvInputs) {
    if (c.attenuationPct < -100 || c.attenuationPct > 100) {
      return {false, "CV input attenuation out of range (-100..+100)."};
    }
    if (c.channelOverride > 16) {
      return {false, "CV input channel override out of range (0..16)."};
    }
  }
  return {true, ""};
}

} // namespace signalhub::kick::adapter
