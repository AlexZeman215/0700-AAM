/*
 * Copyright (c) 2026 SignalHub / Behringer KICK Contributors
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#pragma once

#ifdef SIGNALHUB_ENABLE_BRIDGE

#include <array>
#include <cstdint>
#include <functional>
#include <memory>

#include <signalhub_kick_bridge.h>

namespace kick_ui
{
    /**
     * Native 7-inch touchscreen panel mirroring SignalHub MIDI's standalone KICK tab.
     * Talks directly to signalhub::kick::bridge::KickUiBridge and is compiled only
     * when SIGNALHUB_ENABLE_BRIDGE is defined (default OFF).
     */
    class SignalHubKickPanel : public juce::Component
    {
    public:
        enum class ViewPadMode : uint8_t
        {
            LiveNotes   = 0,
            BankLaunch  = 1,
            StepMonitor = 2
        };

        /** Safe default host adapter logging bridge events without touching the audio thread. */
        class LoggingHostCallbacks : public signalhub::kick::bridge::IKickHostCallbacks
        {
        public:
            std::function<void( uint8_t note, uint8_t vel, bool isOn )> onNoteEvent;
            std::function<void( uint8_t cc, uint8_t value )>            onCcEvent;
            std::function<void()>                                       onPanicEvent;

            void setBpm( uint16_t bpm ) override;
            void setSequenceLength( uint8_t length ) override;
            void setSwingPct( uint8_t swingPct ) override;
            void setMidiChannel( uint8_t channel ) override;
            void setWriteArmed( bool armed ) override;
            void setPadMode( signalhub::kick::PadMode mode ) override;
            void setTouchStripRole( signalhub::kick::TouchStripRole role ) override;
            void loadInitialStep( uint8_t index, const signalhub::kick::SeqStep& step ) override;
            void configureCvOutput( const signalhub::kick::JackAssignment& jack ) override;
            void sendMidiNote( uint8_t channel, uint8_t note, uint8_t velocity, bool isNoteOn ) override;
            void sendMidiCc( uint8_t channel, uint8_t ccNumber, uint8_t value ) override;
            void allNotesOffAndGateLow() override;
        };

        explicit SignalHubKickPanel( signalhub::kick::bridge::IKickHostCallbacks* externalHost = nullptr );
        ~SignalHubKickPanel() override;

        std::function<void()> onCloseRequested;

        signalhub::kick::bridge::KickUiBridge&       bridge() noexcept { return bridge_; }
        const signalhub::kick::bridge::KickUiBridge& bridge() const noexcept { return bridge_; }

        void resetCvInputs();
        void triggerPanic();

        void paint( juce::Graphics& g ) override;
        void resized() override;

    private:
        class PadTile;
        class TouchStripSlider;
        class CvOutputTile;
        class CvInputControl;

        void buildHeader();
        void buildBankBar();
        void buildPadGrid();
        void buildTouchStrip();
        void buildKnobs();
        void buildCvOutputs();
        void buildCvInputs();
        void refreshBankLabels();
        void refreshPadAppearance();
        void handlePadPress( int padIndex, uint8_t note, uint8_t velocity, bool isNoteOn );
        void handleTouchStripChanged( float normalized01 );
        void handleTouchStripReleased();

        static uint16_t countActiveStepsInBank( int bankIndex0To7 ) noexcept;

        LoggingHostCallbacks                  ownedHost_;
        signalhub::kick::bridge::KickUiBridge bridge_;

        int                                     selectedBank_{ 0 };
        ViewPadMode                             viewPadMode_{ ViewPadMode::LiveNotes };
        signalhub::kick::TouchStripRole         stripRole_{ signalhub::kick::kTouchStripRole };
        std::array<float, 4>                    cvOutVolts_{ 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<juce::Rectangle<int>, 6>     cardBounds_{};

        // 1. Header bar
        juce::Label      snapshotBadge_;
        juce::Label      metaLabel_;
        juce::ComboBox   channelSelector_;
        juce::TextButton modeLiveButton_{ "Live Notes" };
        juce::TextButton modeBankButton_{ "Bank Launch" };
        juce::TextButton modeStepButton_{ "Step Monitor" };
        juce::TextButton resetCvButton_{ "Reset CV" };
        juce::TextButton panicButton_{ "PANIC" };
        juce::TextButton closeButton_{ "X" };

        // 2. Bank bar (B1-B8)
        std::array<std::unique_ptr<juce::TextButton>, 8> bankButtons_;

        // 3. 4x4 RGB velocity pad grid
        std::array<std::unique_ptr<PadTile>, 16> pads_;

        // 4. Touch Strip
        juce::Label                       stripTitle_;
        juce::Label                       stripReadout_;
        std::unique_ptr<TouchStripSlider> touchStrip_;

        // 5. 4 Rotary Knobs
        std::array<std::unique_ptr<juce::Slider>, 4> knobs_;
        std::array<std::unique_ptr<juce::Label>, 4>  knobLabels_;
        std::array<std::unique_ptr<juce::Label>, 4>  knobValues_;

        // 6. 4 CV/Gate Output readout tiles
        std::array<std::unique_ptr<CvOutputTile>, 4> cvOutputs_;

        // 7. 8 Live CV Input sliders (4x2 layout)
        std::array<std::unique_ptr<CvInputControl>, 8> cvInputs_;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR( SignalHubKickPanel )
    };
} // namespace kick_ui

#endif // SIGNALHUB_ENABLE_BRIDGE
