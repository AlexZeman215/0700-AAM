// Opt-in live bridge connecting signalhub/ into Behringer KICK (0700-AAM) Kick/ UI
// SPDX-License-Identifier: AGPL-3.0-or-later
// Gate all Kick/ includes and calls behind #ifdef SIGNALHUB_ENABLE_BRIDGE
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "signalhub_kick_adapter.h"

namespace signalhub::kick::bridge {

// Thin interface implemented by Kick/ to receive SignalHub defaults and safe live events.
class IKickHostCallbacks {
 public:
  virtual ~IKickHostCallbacks() = default;

  virtual void setBpm(uint16_t bpm) = 0;
  virtual void setSequenceLength(uint8_t length) = 0;
  virtual void setSwingPct(uint8_t swingPct) = 0;
  virtual void setMidiChannel(uint8_t channel) = 0;
  virtual void setWriteArmed(bool armed) = 0;
  virtual void setPadMode(PadMode mode) = 0;
  virtual void setTouchStripRole(TouchStripRole role) = 0;
  virtual void loadInitialStep(uint8_t index, const SeqStep& step) = 0;
  virtual void configureCvOutput(const JackAssignment& jack) = 0;
  virtual void sendMidiNote(uint8_t channel, uint8_t note, uint8_t velocity, bool isNoteOn) = 0;
  virtual void sendMidiCc(uint8_t channel, uint8_t ccNumber, uint8_t value) = 0;
  virtual void allNotesOffAndGateLow() = 0;
};

class KickUiBridge {
 public:
  explicit KickUiBridge(IKickHostCallbacks& host) : host_(host) {}

  adapter::ValidationResult applyStartupDefaults() {
    const auto check = adapter::validateRig(state_);
    if (!check.ok) return check;

    host_.setBpm(state_.bpm);
    host_.setSequenceLength(state_.sequenceLength);
    host_.setSwingPct(state_.swingPct);
    host_.setMidiChannel(state_.midiChannel);
    host_.setWriteArmed(state_.writeArmed); // Safe default: false (Write OFF)
    host_.setPadMode(state_.padMode);
    host_.setTouchStripRole(state_.touchStripRole);

    for (const auto& jack : kCvGateJacks) {
      host_.configureCvOutput(jack);
    }

    for (uint8_t i = 0; i < state_.sequenceLength; ++i) {
      host_.loadInitialStep(i, kInitialSteps[i]);
    }
    return {true, ""};
  }

  // Returns true if the caller should also record the hit into the sequencer (Write ON only).
  bool handlePadEvent(uint8_t note, uint8_t velocity, bool isNoteOn, uint64_t timestampMs) {
    const uint8_t status = static_cast<uint8_t>((isNoteOn ? 0x90 : 0x80) | ((state_.midiChannel - 1) & 0x0F));
    if (dedup_.shouldDrop(status, note, velocity, timestampMs)) {
      return false;
    }
    host_.sendMidiNote(state_.midiChannel, note, velocity, isNoteOn);
    return isNoteOn && velocity > 0 && state_.writeArmed;
  }

  bool handleKnobChange(uint8_t knobNumber1To4, float normalized01) {
    const float clamped = std::clamp(normalized01, 0.0f, 1.0f);
    const uint8_t ccValue = static_cast<uint8_t>(std::lround(clamped * 127.0f));
    for (const auto& binding : kKnobBindings) {
      if (binding.knobIndex == knobNumber1To4) {
        host_.sendMidiCc(state_.midiChannel, binding.ccNumber, ccValue);
        return true;
      }
    }
    return false;
  }

  static uint8_t resolveCvTargetCc(const char* target, uint8_t cvIndex0To7, uint8_t fallbackCc) noexcept {
    if (target != nullptr) {
      if (std::strcmp(target, "cutoffCc74") == 0) return 74;
      if (std::strcmp(target, "resonanceCc71") == 0) return 71;
      if (std::strcmp(target, "modWheelCc1") == 0) return 1;
      if (std::strcmp(target, "expressionCc11") == 0) return 11;
    }
    return static_cast<uint8_t>(std::min<int>(127, fallbackCc + cvIndex0To7));
  }

  // Maps one of the 8 CV inputs (index 0..7) into MIDI CC using signed attenuation (-100..+100%).
  bool handleCvInput(uint8_t cvIndex0To7, float normalizedVolts, uint8_t fallbackCc = 74) {
    if (cvIndex0To7 >= kCvInputs.size()) return false;
    const auto& input = kCvInputs[cvIndex0To7];
    const uint8_t channel = input.channelOverride > 0 ? input.channelOverride : state_.midiChannel;
    const uint8_t ccValue = adapter::scaleCvInputToCc(normalizedVolts, input.attenuationPct);
    const uint8_t mappedCc = resolveCvTargetCc(input.target, cvIndex0To7, fallbackCc);
    host_.sendMidiCc(channel, mappedCc, ccValue);
    return true;
  }

  void handleStopOrPanic() {
    dedup_.reset();
    host_.allNotesOffAndGateLow();
  }

  void setMidiChannel(uint8_t channel) {
    const uint8_t clamped = static_cast<uint8_t>(std::clamp<int>(channel, 1, 16));
    state_.midiChannel = clamped;
    host_.setMidiChannel(clamped);
  }

  void setPadMode(PadMode mode) {
    state_.padMode = mode;
    host_.setPadMode(mode);
  }

  void setTouchStripRole(TouchStripRole role) {
    state_.touchStripRole = role;
    host_.setTouchStripRole(role);
  }

  void setWriteArmed(bool armed) {
    state_.writeArmed = armed;
    host_.setWriteArmed(armed);
  }

  bool isWriteArmed() const noexcept { return state_.writeArmed; }
  const adapter::RigState& state() const noexcept { return state_; }
  const char* snapshotId() const noexcept { return kRigSnapshotId; }

 private:
  IKickHostCallbacks& host_;
  adapter::RigState state_{};
  adapter::MirrorDedupGuard dedup_{};
};

} // namespace signalhub::kick::bridge
