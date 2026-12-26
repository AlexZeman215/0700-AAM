/*
 * Copyright (c) 2026 SignalHub / Behringer KICK Contributors
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#ifdef SIGNALHUB_ENABLE_BRIDGE

#include "SignalHubKickPanel.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace kick_ui
{
    namespace signalhub_ui_detail
    {
        // SignalHub obsidian hardware palette
        constexpr juce::uint32 kCanvasBg   = 0xFF0F1115;
        constexpr juce::uint32 kPanelCard  = 0xFF151820;
        constexpr juce::uint32 kHairline   = 0xFF272C38;
        constexpr juce::uint32 kTextMain   = 0xFFE5E7EB;
        constexpr juce::uint32 kTextMuted  = 0xFF9CA3AF;
        constexpr juce::uint32 kAmber      = 0xFFF59E0B;
        constexpr juce::uint32 kSky        = 0xFF38BDF8;
        constexpr juce::uint32 kEmerald    = 0xFF22C55E;
        constexpr juce::uint32 kCrimson    = 0xFFEF4444;

        constexpr uint8_t kBasePadNote = 48; // C3

        inline uint64_t nowMs() noexcept
        {
            return static_cast<uint64_t>( juce::Time::getMillisecondCounter() );
        }

        inline juce::String noteName( uint8_t midiNote )
        {
            static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int octave = ( static_cast<int>( midiNote ) / 12 ) - 1;
            return juce::String( kNames[midiNote % 12] ) + juce::String( octave );
        }

        inline bool isBipolarRange( const char* range ) noexcept
        {
            return range != nullptr && std::strcmp( range, "neg5_5V" ) == 0;
        }

        inline juce::String rangeLabel( const char* range )
        {
            if( range == nullptr ) return "0 to +5V";
            if( std::strcmp( range, "neg5_5V" ) == 0 ) return "-5V to +5V";
            if( std::strcmp( range, "0_10V" ) == 0 ) return "0 to +10V";
            return "0 to +5V";
        }

        inline juce::String cvOutputTitle( const char* id, const char* role )
        {
            juce::String prefix = "CV";
            if( id != nullptr )
            {
                if( std::strcmp( id, "cv1" ) == 0 ) prefix = "CV 1";
                else if( std::strcmp( id, "gate1" ) == 0 ) prefix = "Gate 1";
                else if( std::strcmp( id, "cv2" ) == 0 ) prefix = "CV 2";
                else if( std::strcmp( id, "gate2" ) == 0 ) prefix = "Gate 2";
            }

            juce::String roleText = role != nullptr ? juce::String( role ) : juce::String( "Off" );
            if( role != nullptr )
            {
                if( std::strcmp( role, "pitch1vOct" ) == 0 ) roleText = "1V/Oct Pitch";
                else if( std::strcmp( role, "seqGate" ) == 0 ) roleText = "Sequencer Gate";
                else if( std::strcmp( role, "ccLane1" ) == 0 ) roleText = "CC Lane 1 (CV)";
                else if( std::strcmp( role, "clock16th" ) == 0 ) roleText = "Clock Trigger (1/16)";
            }
            return prefix + ": " + roleText;
        }

        inline juce::String cvInputTitle( const char* id, const char* target )
        {
            juce::String label = id != nullptr ? juce::String( id ) : juce::String( "CV In" );
            if( id != nullptr && std::strncmp( id, "cvIn", 4 ) == 0 )
                label = "CV In " + juce::String( id + 4 );

            juce::String desc = target != nullptr ? juce::String( target ) : juce::String( "Off" );
            if( target != nullptr )
            {
                if( std::strcmp( target, "cutoffCc74" ) == 0 ) desc = "Filter Cutoff (CC 74)";
                else if( std::strcmp( target, "resonanceCc71" ) == 0 ) desc = "Resonance (CC 71)";
                else if( std::strcmp( target, "modWheelCc1" ) == 0 ) desc = "Mod Wheel (CC 1)";
                else if( std::strcmp( target, "expressionCc11" ) == 0 ) desc = "Expression (CC 11)";
                else if( std::strcmp( target, "seqTranspose" ) == 0 ) desc = "BruteSeq Transpose";
                else if( std::strcmp( target, "seqSwing" ) == 0 ) desc = "BruteSeq Swing %";
                else if( std::strcmp( target, "eucRotate" ) == 0 ) desc = "Euclidean Rotate";
                else if( std::strcmp( target, "clockInReset" ) == 0 ) desc = "Clock In / Reset";
            }
            return label + ": " + desc;
        }

        inline void styleButton( juce::TextButton& b, juce::uint32 fill, juce::uint32 text, juce::uint32 border = kHairline )
        {
            b.setColour( juce::TextButton::buttonColourId, juce::Colour( fill ) );
            b.setColour( juce::TextButton::buttonOnColourId, juce::Colour( fill ).brighter( 0.15f ) );
            b.setColour( juce::TextButton::textColourOffId, juce::Colour( text ) );
            b.setColour( juce::TextButton::textColourOnId, juce::Colour( text ) );
            b.setColour( juce::ComboBox::outlineColourId, juce::Colour( border ) );
        }
    } // namespace signalhub_ui_detail

    // -------------------------------------------------------------------------
    // LoggingHostCallbacks
    // -------------------------------------------------------------------------
    void SignalHubKickPanel::LoggingHostCallbacks::setBpm( uint16_t bpm )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setBpm(" + juce::String( bpm ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setSequenceLength( uint8_t length )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setSequenceLength(" + juce::String( length ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setSwingPct( uint8_t swingPct )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setSwingPct(" + juce::String( swingPct ) + "%)" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setMidiChannel( uint8_t channel )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setMidiChannel(" + juce::String( channel ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setWriteArmed( bool armed )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setWriteArmed(" + juce::String( armed ? "ON" : "OFF" ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setPadMode( signalhub::kick::PadMode mode )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setPadMode(" + juce::String( static_cast<int>( mode ) ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::setTouchStripRole( signalhub::kick::TouchStripRole role )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] setTouchStripRole(" + juce::String( static_cast<int>( role ) ) + ")" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::loadInitialStep( uint8_t index, const signalhub::kick::SeqStep& step )
    {
        if( index == 0 )
            juce::Logger::writeToLog( "[SignalHubBridge] loadInitialStep first active=" + juce::String( step.active ? 1 : 0 ) + " note=" + juce::String( step.note ) );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::configureCvOutput( const signalhub::kick::JackAssignment& jack )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] configureCvOutput " + juce::String( jack.id ) + " -> " + juce::String( jack.role ) + " [" + juce::String( jack.range ) + "]" );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::sendMidiNote( uint8_t channel, uint8_t note, uint8_t velocity, bool isNoteOn )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] MIDI " + juce::String( isNoteOn ? "NoteOn" : "NoteOff" )
                                  + " ch=" + juce::String( channel )
                                  + " note=" + juce::String( note )
                                  + " vel=" + juce::String( velocity ) );
        if( onNoteEvent )
            onNoteEvent( note, velocity, isNoteOn );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::sendMidiCc( uint8_t channel, uint8_t ccNumber, uint8_t value )
    {
        juce::Logger::writeToLog( "[SignalHubBridge] MIDI CC ch=" + juce::String( channel )
                                  + " cc=" + juce::String( ccNumber )
                                  + " val=" + juce::String( value ) );
        if( onCcEvent )
            onCcEvent( ccNumber, value );
    }

    void SignalHubKickPanel::LoggingHostCallbacks::allNotesOffAndGateLow()
    {
        juce::Logger::writeToLog( "[SignalHubBridge] PANIC: All Notes Off + Gate LOW" );
        if( onPanicEvent )
            onPanicEvent();
    }

    // -------------------------------------------------------------------------
    // PadTile: pointer/touch velocity pad with guaranteed Note Off on up/exit
    // -------------------------------------------------------------------------
    class SignalHubKickPanel::PadTile : public juce::Component
    {
    public:
        explicit PadTile( int index ) : padIndex_( index )
        {
            setRepaintsOnMouseActivity( true );
        }

        std::function<void( int padIndex, uint8_t note, uint8_t velocity, bool isNoteOn )> onPadEvent;

        void configure( uint8_t note, const juce::String& title, const juce::String& subtitle, juce::Colour accent, bool stepActive )
        {
            note_       = note;
            title_      = title;
            subtitle_   = subtitle;
            accent_     = accent;
            stepActive_ = stepActive;
            repaint();
        }

        void clearActive()
        {
            if( isDown_ )
            {
                isDown_ = false;
                repaint();
            }
        }

        void mouseDown( const juce::MouseEvent& e ) override
        {
            const float h = std::max( 1.0f, static_cast<float>( getHeight() ) );
            const float yNorm = std::clamp( 1.0f - ( e.position.y / h ), 0.0f, 1.0f );
            lastVelocity_ = static_cast<uint8_t>( std::clamp( static_cast<int>( std::lround( 40.0f + yNorm * 87.0f ) ), 1, 127 ) );
            isDown_ = true;
            repaint();
            if( onPadEvent )
                onPadEvent( padIndex_, note_, lastVelocity_, true );
        }

        void mouseUp( const juce::MouseEvent& ) override
        {
            releaseIfDown();
        }

        void mouseExit( const juce::MouseEvent& ) override
        {
            // Always release on pointer exit to prevent stuck notes on touchscreens.
            releaseIfDown();
        }

        void paint( juce::Graphics& g ) override
        {
            auto r = getLocalBounds().toFloat().reduced( 1.0f );
            const juce::Colour baseFill = isDown_
                                              ? accent_.withAlpha( 0.42f )
                                              : ( stepActive_ ? juce::Colour( 0xFF1E2430 ) : juce::Colour( 0xFF12151C ) );
            g.setColour( baseFill );
            g.fillRoundedRectangle( r, 6.0f );

            g.setColour( isDown_ ? accent_ : ( stepActive_ ? accent_.withAlpha( 0.72f ) : juce::Colour( signalhub_ui_detail::kHairline ) ) );
            g.drawRoundedRectangle( r, 6.0f, isDown_ ? 2.0f : 1.0f );

            // Top RGB LED strip
            auto strip = r.removeFromTop( 4.0f ).reduced( 8.0f, 0.0f ).translated( 0.0f, 3.0f );
            g.setColour( isDown_ ? accent_ : ( stepActive_ ? accent_.withAlpha( 0.55f ) : juce::Colour( 0xFF272C38 ) ) );
            g.fillRoundedRectangle( strip, 2.0f );

            g.setColour( juce::Colour( signalhub_ui_detail::kTextMain ) );
            g.setFont( juce::Font( 13.0f, juce::Font::bold ) );
            g.drawText( title_, getLocalBounds().reduced( 4, 8 ), juce::Justification::centred, false );

            g.setColour( isDown_ ? accent_.brighter( 0.25f ) : juce::Colour( signalhub_ui_detail::kTextMuted ) );
            g.setFont( juce::Font( 10.0f, juce::Font::plain ) );
            g.drawText( isDown_ ? ( "VEL " + juce::String( lastVelocity_ ) ) : subtitle_,
                        getLocalBounds().removeFromBottom( 16 ).reduced( 4, 0 ),
                        juce::Justification::centred,
                        false );
        }

    private:
        void releaseIfDown()
        {
            if( !isDown_ ) return;
            isDown_ = false;
            repaint();
            if( onPadEvent )
                onPadEvent( padIndex_, note_, 0, false );
        }

        int          padIndex_{ 0 };
        uint8_t      note_{ 48 };
        uint8_t      lastVelocity_{ 100 };
        bool         isDown_{ false };
        bool         stepActive_{ false };
        juce::String title_;
        juce::String subtitle_;
        juce::Colour accent_{ signalhub_ui_detail::kEmerald };
    };

    // -------------------------------------------------------------------------
    // TouchStripSlider: notifies on release so Pitch Bend snaps back to center
    // -------------------------------------------------------------------------
    class SignalHubKickPanel::TouchStripSlider : public juce::Slider
    {
    public:
        std::function<void()> onReleased;

        TouchStripSlider()
            : juce::Slider( juce::Slider::LinearHorizontal, juce::Slider::NoTextBox )
        {
            setRange( 0.0, 1.0, 0.001 );
            setValue( 0.0, juce::dontSendNotification );
            setColour( juce::Slider::trackColourId, juce::Colour( signalhub_ui_detail::kSky ) );
            setColour( juce::Slider::backgroundColourId, juce::Colour( 0xFF0B0D11 ) );
            setColour( juce::Slider::thumbColourId, juce::Colour( signalhub_ui_detail::kAmber ) );
        }

        void mouseUp( const juce::MouseEvent& e ) override
        {
            juce::Slider::mouseUp( e );
            if( onReleased )
                onReleased();
        }
    };

    // -------------------------------------------------------------------------
    // CvOutputTile: readout card for one CV/Gate output jack
    // -------------------------------------------------------------------------
    class SignalHubKickPanel::CvOutputTile : public juce::Component
    {
    public:
        void setInfo( const juce::String& title, const juce::String& rangeText, juce::Colour accent )
        {
            title_     = title;
            rangeText_ = rangeText;
            accent_    = accent;
            repaint();
        }

        void setVoltage( float volts )
        {
            volts_ = std::clamp( volts, 0.0f, 10.0f );
            repaint();
        }

        void paint( juce::Graphics& g ) override
        {
            auto r = getLocalBounds().toFloat().reduced( 1.0f );
            g.setColour( juce::Colour( 0xFF10131A ) );
            g.fillRoundedRectangle( r, 6.0f );
            g.setColour( juce::Colour( signalhub_ui_detail::kHairline ) );
            g.drawRoundedRectangle( r, 6.0f, 1.0f );

            auto inner = getLocalBounds().reduced( 8, 5 );
            g.setColour( juce::Colour( signalhub_ui_detail::kTextMain ) );
            g.setFont( juce::Font( 11.0f, juce::Font::bold ) );
            g.drawText( title_, inner.removeFromTop( 14 ), juce::Justification::centredLeft, true );

            auto bottom = inner.removeFromBottom( 14 );
            g.setColour( juce::Colour( signalhub_ui_detail::kTextMuted ) );
            g.setFont( juce::Font( 10.0f ) );
            g.drawText( "[" + rangeText_ + "]", bottom.removeFromLeft( bottom.getWidth() / 2 ), juce::Justification::centredLeft, false );

            g.setColour( volts_ > 0.01f ? accent_ : juce::Colour( signalhub_ui_detail::kTextMuted ) );
            g.setFont( juce::Font( 12.0f, juce::Font::bold ) );
            g.drawText( juce::String( volts_, 2 ) + " V", bottom, juce::Justification::centredRight, false );

            auto meter = inner.reduced( 0, 4 ).toFloat();
            g.setColour( juce::Colour( 0xFF202530 ) );
            g.fillRoundedRectangle( meter, 2.0f );
            const float norm = std::clamp( volts_ / 5.0f, 0.0f, 1.0f );
            if( norm > 0.001f )
            {
                g.setColour( accent_ );
                g.fillRoundedRectangle( meter.withWidth( meter.getWidth() * norm ), 2.0f );
            }
        }

    private:
        juce::String title_;
        juce::String rangeText_{ "0 to +5V" };
        juce::Colour accent_{ signalhub_ui_detail::kAmber };
        float        volts_{ 0.0f };
    };

    // -------------------------------------------------------------------------
    // CvInputControl: live CV input slider with voltage + scaled CC readout
    // -------------------------------------------------------------------------
    class SignalHubKickPanel::CvInputControl : public juce::Component
    {
    public:
        CvInputControl( uint8_t index0To7, const signalhub::kick::CvInputBinding& binding )
            : index_( index0To7 )
            , binding_( binding )
            , bipolar_( signalhub_ui_detail::isBipolarRange( binding.range ) )
        {
            title_.setText( signalhub_ui_detail::cvInputTitle( binding.id, binding.target ), juce::dontSendNotification );
            title_.setFont( juce::Font( 10.5f, juce::Font::bold ) );
            title_.setColour( juce::Label::textColourId, juce::Colour( signalhub_ui_detail::kTextMain ) );
            title_.setMinimumHorizontalScale( 0.7f );
            addAndMakeVisible( title_ );

            meta_.setText( "[" + signalhub_ui_detail::rangeLabel( binding.range ) + ", " + juce::String( binding.attenuationPct ) + "%]", juce::dontSendNotification );
            meta_.setFont( juce::Font( 9.5f ) );
            meta_.setColour( juce::Label::textColourId, juce::Colour( signalhub_ui_detail::kTextMuted ) );
            addAndMakeVisible( meta_ );

            readout_.setFont( juce::Font( 10.0f, juce::Font::bold ) );
            readout_.setColour( juce::Label::textColourId, juce::Colour( signalhub_ui_detail::kSky ) );
            readout_.setJustificationType( juce::Justification::centredRight );
            addAndMakeVisible( readout_ );

            slider_.setSliderStyle( juce::Slider::LinearHorizontal );
            slider_.setTextBoxStyle( juce::Slider::NoTextBox, false, 0, 0 );
            slider_.setRange( bipolar_ ? -5.0 : 0.0, 5.0, 0.01 );
            slider_.setValue( 0.0, juce::dontSendNotification );
            slider_.setColour( juce::Slider::backgroundColourId, juce::Colour( 0xFF0B0D11 ) );
            slider_.setColour( juce::Slider::trackColourId, juce::Colour( bipolar_ ? signalhub_ui_detail::kAmber : signalhub_ui_detail::kEmerald ) );
            slider_.setColour( juce::Slider::thumbColourId, juce::Colour( signalhub_ui_detail::kTextMain ) );
            slider_.onValueChange = [this]() {
                const float normVolts = normalizedVolts();
                const uint8_t cc = signalhub::kick::adapter::scaleCvInputToCc( normVolts, binding_.attenuationPct );
                updateReadout( static_cast<float>( slider_.getValue() ), cc );
                if( onCvChanged )
                    onCvChanged( index_, normVolts );
            };
            addAndMakeVisible( slider_ );

            updateReadout( 0.0f, signalhub::kick::adapter::scaleCvInputToCc( 0.0f, binding_.attenuationPct ) );
        }

        std::function<void( uint8_t cvIndex, float normalizedVolts )> onCvChanged;

        void reset()
        {
            slider_.setValue( 0.0, juce::sendNotificationSync );
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced( 6, 4 );
            auto top = r.removeFromTop( 14 );
            readout_.setBounds( top.removeFromRight( 88 ) );
            title_.setBounds( top );
            meta_.setBounds( r.removeFromBottom( 12 ) );
            slider_.setBounds( r );
        }

        void paint( juce::Graphics& g ) override
        {
            auto r = getLocalBounds().toFloat().reduced( 1.0f );
            g.setColour( juce::Colour( 0xFF10131A ) );
            g.fillRoundedRectangle( r, 6.0f );
            g.setColour( juce::Colour( signalhub_ui_detail::kHairline ) );
            g.drawRoundedRectangle( r, 6.0f, 1.0f );
        }

    private:
        float normalizedVolts() const noexcept
        {
            const float v = static_cast<float>( slider_.getValue() );
            return std::clamp( v / 5.0f, -1.0f, 1.0f );
        }

        void updateReadout( float volts, uint8_t cc )
        {
            const juce::String sign = ( bipolar_ && volts > 0.005f ) ? "+" : "";
            readout_.setText( sign + juce::String( volts, 2 ) + "V · CC " + juce::String( cc ), juce::dontSendNotification );
        }

        uint8_t                         index_{ 0 };
        signalhub::kick::CvInputBinding binding_;
        bool                            bipolar_{ false };
        juce::Label                     title_;
        juce::Label                     meta_;
        juce::Label                     readout_;
        juce::Slider                    slider_;
    };

    // -------------------------------------------------------------------------
    // SignalHubKickPanel
    // -------------------------------------------------------------------------
    SignalHubKickPanel::SignalHubKickPanel( signalhub::kick::bridge::IKickHostCallbacks* externalHost )
        : bridge_( externalHost != nullptr ? *externalHost : ownedHost_ )
    {
        const auto initResult = bridge_.applyStartupDefaults();
        if( !initResult.ok )
            juce::Logger::writeToLog( "[SignalHubKickPanel] Rig validation warning: " + juce::String( initResult.error ) );

        buildHeader();
        buildBankBar();
        buildPadGrid();
        buildTouchStrip();
        buildKnobs();
        buildCvOutputs();
        buildCvInputs();

        refreshBankLabels();
        refreshPadAppearance();
    }

    SignalHubKickPanel::~SignalHubKickPanel()
    {
        triggerPanic();
    }

    uint16_t SignalHubKickPanel::countActiveStepsInBank( int bankIndex0To7 ) noexcept
    {
        const std::size_t start = static_cast<std::size_t>( bankIndex0To7 ) * 16u;
        const std::size_t total = signalhub::kick::kInitialSteps.size();
        if( start >= total )
            return 0;

        uint16_t count = 0;
        const std::size_t end = std::min( start + 16u, total );
        for( std::size_t i = start; i < end; ++i )
        {
            if( signalhub::kick::kInitialSteps[i].active )
                ++count;
        }
        return count;
    }

    void SignalHubKickPanel::buildHeader()
    {
        using namespace signalhub_ui_detail;

        snapshotBadge_.setText( "#" + juce::String( bridge_.snapshotId() ), juce::dontSendNotification );
        snapshotBadge_.setFont( juce::Font( 13.0f, juce::Font::bold ) );
        snapshotBadge_.setColour( juce::Label::textColourId, juce::Colour( kAmber ) );
        snapshotBadge_.setColour( juce::Label::backgroundColourId, juce::Colour( 0xFF1F1A10 ) );
        snapshotBadge_.setColour( juce::Label::outlineColourId, juce::Colour( kAmber ).withAlpha( 0.55f ) );
        snapshotBadge_.setJustificationType( juce::Justification::centred );
        addAndMakeVisible( snapshotBadge_ );

        metaLabel_.setText( juce::String( signalhub::kick::kSequenceName )
                                + " · " + juce::String( signalhub::kick::kDefaultBpm ) + " BPM · "
                                + juce::String( signalhub::kick::kSwingPct ) + "% swing · Write "
                                + ( bridge_.isWriteArmed() ? "ON" : "OFF" ),
                            juce::dontSendNotification );
        metaLabel_.setFont( juce::Font( 11.5f ) );
        metaLabel_.setColour( juce::Label::textColourId, juce::Colour( kTextMuted ) );
        addAndMakeVisible( metaLabel_ );

        for( int ch = 1; ch <= 16; ++ch )
            channelSelector_.addItem( "Ch " + juce::String( ch ), ch );
        channelSelector_.setSelectedId( static_cast<int>( signalhub::kick::kMidiChannel ), juce::dontSendNotification );
        channelSelector_.setColour( juce::ComboBox::backgroundColourId, juce::Colour( kPanelCard ) );
        channelSelector_.setColour( juce::ComboBox::textColourId, juce::Colour( kTextMain ) );
        channelSelector_.setColour( juce::ComboBox::outlineColourId, juce::Colour( kHairline ) );
        channelSelector_.onChange = [this]() {
            const int id = channelSelector_.getSelectedId();
            if( id >= 1 && id <= 16 )
                bridge_.setMidiChannel( static_cast<uint8_t>( id ) );
        };
        addAndMakeVisible( channelSelector_ );

        auto wireMode = [this]( juce::TextButton& btn, ViewPadMode mode ) {
            btn.onClick = [this, mode]() {
                viewPadMode_ = mode;
                const auto bridgeMode = ( mode == ViewPadMode::BankLaunch )
                                            ? signalhub::kick::PadMode::BankLaunch
                                            : ( mode == ViewPadMode::StepMonitor ? signalhub::kick::PadMode::StepEdit : signalhub::kick::PadMode::LiveNotes );
                bridge_.setPadMode( bridgeMode );
                refreshPadAppearance();
            };
            addAndMakeVisible( btn );
        };
        wireMode( modeLiveButton_, ViewPadMode::LiveNotes );
        wireMode( modeBankButton_, ViewPadMode::BankLaunch );
        wireMode( modeStepButton_, ViewPadMode::StepMonitor );

        styleButton( resetCvButton_, kPanelCard, kSky, kSky );
        resetCvButton_.onClick = [this]() { resetCvInputs(); };
        addAndMakeVisible( resetCvButton_ );

        styleButton( panicButton_, kCrimson, 0xFFFFFFFF, kCrimson );
        panicButton_.onClick = [this]() { triggerPanic(); };
        addAndMakeVisible( panicButton_ );

        styleButton( closeButton_, kPanelCard, kTextMuted, kHairline );
        closeButton_.onClick = [this]() {
            if( onCloseRequested )
                onCloseRequested();
        };
        addAndMakeVisible( closeButton_ );
    }

    void SignalHubKickPanel::buildBankBar()
    {
        for( int i = 0; i < 8; ++i )
        {
            bankButtons_[i] = std::make_unique<juce::TextButton>();
            bankButtons_[i]->onClick = [this, i]() {
                selectedBank_ = i;
                refreshBankLabels();
                refreshPadAppearance();
            };
            addAndMakeVisible( *bankButtons_[i] );
        }
    }

    void SignalHubKickPanel::buildPadGrid()
    {
        for( int i = 0; i < 16; ++i )
        {
            pads_[i] = std::make_unique<PadTile>( i );
            pads_[i]->onPadEvent = [this]( int idx, uint8_t note, uint8_t vel, bool isOn ) {
                handlePadPress( idx, note, vel, isOn );
            };
            addAndMakeVisible( *pads_[i] );
        }
    }

    void SignalHubKickPanel::buildTouchStrip()
    {
        using namespace signalhub_ui_detail;

        const juce::String roleName = ( stripRole_ == signalhub::kick::TouchStripRole::PitchBend )
                                          ? "Pitch Bend (center snap)"
                                          : ( stripRole_ == signalhub::kick::TouchStripRole::CutoffMacro
                                                  ? "Cutoff Macro"
                                                  : ( stripRole_ == signalhub::kick::TouchStripRole::VelocityScale ? "Velocity Scale" : "Mod Wheel (CC 1)" ) );

        stripTitle_.setText( "Touch Strip · " + roleName, juce::dontSendNotification );
        stripTitle_.setFont( juce::Font( 11.0f, juce::Font::bold ) );
        stripTitle_.setColour( juce::Label::textColourId, juce::Colour( kTextMain ) );
        addAndMakeVisible( stripTitle_ );

        stripReadout_.setText( "0", juce::dontSendNotification );
        stripReadout_.setFont( juce::Font( 11.0f, juce::Font::bold ) );
        stripReadout_.setColour( juce::Label::textColourId, juce::Colour( kAmber ) );
        stripReadout_.setJustificationType( juce::Justification::centredRight );
        addAndMakeVisible( stripReadout_ );

        touchStrip_ = std::make_unique<TouchStripSlider>();
        if( stripRole_ == signalhub::kick::TouchStripRole::PitchBend )
            touchStrip_->setValue( 0.5, juce::dontSendNotification );
        touchStrip_->onValueChange = [this]() {
            handleTouchStripChanged( static_cast<float>( touchStrip_->getValue() ) );
        };
        touchStrip_->onReleased = [this]() {
            handleTouchStripReleased();
        };
        addAndMakeVisible( *touchStrip_ );
    }

    void SignalHubKickPanel::buildKnobs()
    {
        using namespace signalhub_ui_detail;

        for( std::size_t i = 0; i < 4; ++i )
        {
            const auto& binding = signalhub::kick::kKnobBindings[i];

            knobs_[i] = std::make_unique<juce::Slider>( juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox );
            knobs_[i]->setRange( 0.0, 1.0, 0.001 );
            knobs_[i]->setValue( i == 0 ? 0.72 : ( i == 1 ? 0.25 : 0.35 ), juce::dontSendNotification );
            knobs_[i]->setColour( juce::Slider::rotarySliderFillColourId, juce::Colour( kAmber ) );
            knobs_[i]->setColour( juce::Slider::rotarySliderOutlineColourId, juce::Colour( kHairline ) );
            knobs_[i]->setColour( juce::Slider::thumbColourId, juce::Colour( kTextMain ) );
            knobs_[i]->onValueChange = [this, i, binding]() {
                const float norm = static_cast<float>( knobs_[i]->getValue() );
                const int ccVal = static_cast<int>( std::lround( norm * 127.0f ) );
                knobValues_[i]->setText( "CC " + juce::String( binding.ccNumber ) + ": " + juce::String( ccVal ), juce::dontSendNotification );
                bridge_.handleKnobChange( binding.knobIndex, norm );
                if( i == 0 )
                {
                    cvOutVolts_[2] = norm * 5.0f;
                    cvOutputs_[2]->setVoltage( cvOutVolts_[2] );
                }
            };
            addAndMakeVisible( *knobs_[i] );

            knobLabels_[i] = std::make_unique<juce::Label>();
            knobLabels_[i]->setText( "K" + juce::String( binding.knobIndex ) + ": " + juce::String( binding.label ), juce::dontSendNotification );
            knobLabels_[i]->setFont( juce::Font( 10.5f, juce::Font::bold ) );
            knobLabels_[i]->setColour( juce::Label::textColourId, juce::Colour( kTextMain ) );
            knobLabels_[i]->setJustificationType( juce::Justification::centred );
            addAndMakeVisible( *knobLabels_[i] );

            knobValues_[i] = std::make_unique<juce::Label>();
            const int initVal = static_cast<int>( std::lround( knobs_[i]->getValue() * 127.0 ) );
            knobValues_[i]->setText( "CC " + juce::String( binding.ccNumber ) + ": " + juce::String( initVal ), juce::dontSendNotification );
            knobValues_[i]->setFont( juce::Font( 10.0f ) );
            knobValues_[i]->setColour( juce::Label::textColourId, juce::Colour( kSky ) );
            knobValues_[i]->setJustificationType( juce::Justification::centred );
            addAndMakeVisible( *knobValues_[i] );
        }
    }

    void SignalHubKickPanel::buildCvOutputs()
    {
        using namespace signalhub_ui_detail;

        const std::array<juce::Colour, 4> accents = {
            juce::Colour( kAmber ),
            juce::Colour( kEmerald ),
            juce::Colour( kSky ),
            juce::Colour( kAmber )
        };
        for( std::size_t i = 0; i < 4; ++i )
        {
            const auto& jack = signalhub::kick::kCvGateJacks[i];
            cvOutputs_[i] = std::make_unique<CvOutputTile>();
            cvOutputs_[i]->setInfo( cvOutputTitle( jack.id, jack.role ), rangeLabel( jack.range ), accents[i] );
            addAndMakeVisible( *cvOutputs_[i] );
        }
    }

    void SignalHubKickPanel::buildCvInputs()
    {
        for( std::size_t i = 0; i < 8; ++i )
        {
            cvInputs_[i] = std::make_unique<CvInputControl>( static_cast<uint8_t>( i ), signalhub::kick::kCvInputs[i] );
            cvInputs_[i]->onCvChanged = [this]( uint8_t idx, float normVolts ) {
                bridge_.handleCvInput( idx, normVolts, 74 );
            };
            addAndMakeVisible( *cvInputs_[i] );
        }
    }

    void SignalHubKickPanel::refreshBankLabels()
    {
        using namespace signalhub_ui_detail;

        for( int i = 0; i < 8; ++i )
        {
            const uint16_t active = countActiveStepsInBank( i );
            const bool isSel = ( i == selectedBank_ );
            bankButtons_[i]->setButtonText( "B" + juce::String( i + 1 ) + " (" + juce::String( active ) + "/16)" );
            styleButton( *bankButtons_[i],
                         isSel ? 0xFF282012 : kPanelCard,
                         isSel ? kAmber : ( active > 0 ? kTextMain : kTextMuted ),
                         isSel ? kAmber : kHairline );
        }
    }

    void SignalHubKickPanel::refreshPadAppearance()
    {
        using namespace signalhub_ui_detail;

        styleButton( modeLiveButton_, viewPadMode_ == ViewPadMode::LiveNotes ? 0xFF13261B : kPanelCard, viewPadMode_ == ViewPadMode::LiveNotes ? kEmerald : kTextMuted, viewPadMode_ == ViewPadMode::LiveNotes ? kEmerald : kHairline );
        styleButton( modeBankButton_, viewPadMode_ == ViewPadMode::BankLaunch ? 0xFF11232E : kPanelCard, viewPadMode_ == ViewPadMode::BankLaunch ? kSky : kTextMuted, viewPadMode_ == ViewPadMode::BankLaunch ? kSky : kHairline );
        styleButton( modeStepButton_, viewPadMode_ == ViewPadMode::StepMonitor ? 0xFF282012 : kPanelCard, viewPadMode_ == ViewPadMode::StepMonitor ? kAmber : kTextMuted, viewPadMode_ == ViewPadMode::StepMonitor ? kAmber : kHairline );

        const int bankOffset = selectedBank_ * 16;
        for( int i = 0; i < 16; ++i )
        {
            const int stepIdx = bankOffset + i;
            const bool hasStep = ( stepIdx >= 0 && static_cast<std::size_t>( stepIdx ) < signalhub::kick::kInitialSteps.size() );
            const bool stepActive = hasStep && signalhub::kick::kInitialSteps[static_cast<std::size_t>( stepIdx )].active;

            if( viewPadMode_ == ViewPadMode::BankLaunch )
            {
                const int b = i % 8;
                const uint8_t note = static_cast<uint8_t>( kBasePadNote + i );
                pads_[i]->configure( note, "Bank " + juce::String( b + 1 ), juce::String( countActiveStepsInBank( b ) ) + " active", juce::Colour( kSky ), countActiveStepsInBank( b ) > 0 );
            }
            else if( viewPadMode_ == ViewPadMode::StepMonitor )
            {
                const uint8_t note = hasStep ? signalhub::kick::kInitialSteps[static_cast<std::size_t>( stepIdx )].note : static_cast<uint8_t>( kBasePadNote + i );
                const juce::String sub = hasStep ? ( noteName( note ) + ( stepActive ? " · ON" : " · --" ) ) : "empty";
                pads_[i]->configure( note, "S" + juce::String( stepIdx + 1 ), sub, juce::Colour( kAmber ), stepActive );
            }
            else
            {
                const uint8_t note = static_cast<uint8_t>( kBasePadNote + i );
                pads_[i]->configure( note, noteName( note ), "Pad " + juce::String( i + 1 ), juce::Colour( kEmerald ), stepActive );
            }
        }
    }

    void SignalHubKickPanel::handlePadPress( int padIndex, uint8_t note, uint8_t velocity, bool isNoteOn )
    {
        if( viewPadMode_ == ViewPadMode::BankLaunch && isNoteOn )
        {
            selectedBank_ = padIndex % 8;
            refreshBankLabels();
        }

        // Write OFF default is honored directly by KickUiBridge::handlePadEvent.
        bridge_.handlePadEvent( note, velocity, isNoteOn, signalhub_ui_detail::nowMs() );

        if( isNoteOn )
        {
            cvOutVolts_[0] = std::clamp( static_cast<float>( static_cast<int>( note ) - 36 ) / 12.0f, 0.0f, 5.0f );
            cvOutVolts_[1] = 5.0f;
            cvOutVolts_[3] = 5.0f;
        }
        else
        {
            cvOutVolts_[1] = 0.0f;
            cvOutVolts_[3] = 0.0f;
        }
        cvOutputs_[0]->setVoltage( cvOutVolts_[0] );
        cvOutputs_[1]->setVoltage( cvOutVolts_[1] );
        cvOutputs_[3]->setVoltage( cvOutVolts_[3] );
    }

    void SignalHubKickPanel::handleTouchStripChanged( float normalized01 )
    {
        const uint8_t ccVal = static_cast<uint8_t>( std::clamp( static_cast<int>( std::lround( normalized01 * 127.0f ) ), 0, 127 ) );
        if( stripRole_ == signalhub::kick::TouchStripRole::PitchBend )
        {
            const int signedVal = static_cast<int>( std::lround( ( normalized01 - 0.5f ) * 2.0f * 100.0f ) );
            stripReadout_.setText( ( signedVal > 0 ? "+" : "" ) + juce::String( signedVal ) + "%", juce::dontSendNotification );
        }
        else if( stripRole_ == signalhub::kick::TouchStripRole::CutoffMacro )
        {
            stripReadout_.setText( "CC 74: " + juce::String( ccVal ), juce::dontSendNotification );
            bridge_.handleKnobChange( 1, normalized01 );
        }
        else
        {
            stripReadout_.setText( "CC 1: " + juce::String( ccVal ), juce::dontSendNotification );
            bridge_.handleCvInput( 2, ( normalized01 * 2.0f ) - 1.0f, 1 );
        }
    }

    void SignalHubKickPanel::handleTouchStripReleased()
    {
        if( stripRole_ == signalhub::kick::TouchStripRole::PitchBend && touchStrip_ != nullptr )
            touchStrip_->setValue( 0.5, juce::sendNotificationSync );
    }

    void SignalHubKickPanel::resetCvInputs()
    {
        for( auto& cv : cvInputs_ )
            cv->reset();
        cvOutVolts_.fill( 0.0f );
        for( std::size_t i = 0; i < 4; ++i )
            cvOutputs_[i]->setVoltage( 0.0f );
    }

    void SignalHubKickPanel::triggerPanic()
    {
        bridge_.handleStopOrPanic();
        for( auto& p : pads_ )
            if( p != nullptr ) p->clearActive();
        cvOutVolts_.fill( 0.0f );
        for( auto& out : cvOutputs_ )
            if( out != nullptr ) out->setVoltage( 0.0f );
    }

    void SignalHubKickPanel::paint( juce::Graphics& g )
    {
        using namespace signalhub_ui_detail;

        g.fillAll( juce::Colour( kCanvasBg ) );
        for( const auto& card : cardBounds_ )
        {
            if( card.isEmpty() ) continue;
            auto rf = card.toFloat();
            g.setColour( juce::Colour( kPanelCard ) );
            g.fillRoundedRectangle( rf, 8.0f );
            g.setColour( juce::Colour( kHairline ) );
            g.drawRoundedRectangle( rf, 8.0f, 1.0f );
        }
    }

    void SignalHubKickPanel::resized()
    {
        const int pad = 8;
        auto area = getLocalBounds().reduced( pad );

        // 1. Header bar card
        auto headerCard = area.removeFromTop( 42 );
        cardBounds_[0] = headerCard;
        {
            auto h = headerCard.reduced( 6, 6 );
            snapshotBadge_.setBounds( h.removeFromLeft( 96 ) );
            h.removeFromLeft( 6 );
            closeButton_.setBounds( h.removeFromRight( 30 ) );
            h.removeFromRight( 6 );
            panicButton_.setBounds( h.removeFromRight( 68 ) );
            h.removeFromRight( 6 );
            resetCvButton_.setBounds( h.removeFromRight( 76 ) );
            h.removeFromRight( 6 );
            modeStepButton_.setBounds( h.removeFromRight( 90 ) );
            h.removeFromRight( 4 );
            modeBankButton_.setBounds( h.removeFromRight( 86 ) );
            h.removeFromRight( 4 );
            modeLiveButton_.setBounds( h.removeFromRight( 82 ) );
            h.removeFromRight( 6 );
            channelSelector_.setBounds( h.removeFromRight( 72 ) );
            h.removeFromRight( 8 );
            metaLabel_.setBounds( h );
        }

        area.removeFromTop( pad );

        // 2. Bank bar (B1-B8)
        auto bankCard = area.removeFromTop( 34 );
        cardBounds_[1] = bankCard;
        {
            auto b = bankCard.reduced( 4, 4 );
            const int bw = b.getWidth() / 8;
            for( int i = 0; i < 8; ++i )
                bankButtons_[i]->setBounds( b.removeFromLeft( bw ).reduced( 2, 0 ) );
        }

        area.removeFromTop( pad );

        // 7. Bottom row: 8 Live CV Input sliders (4x2 layout)
        const int cvInHeight = std::max( 108, area.getHeight() * 28 / 100 );
        auto cvInCard = area.removeFromBottom( cvInHeight );
        cardBounds_[5] = cvInCard;
        {
            auto c = cvInCard.reduced( 6, 6 );
            const int rowH = c.getHeight() / 2;
            for( int row = 0; row < 2; ++row )
            {
                auto r = c.removeFromTop( rowH );
                const int colW = r.getWidth() / 4;
                for( int col = 0; col < 4; ++col )
                    cvInputs_[row * 4 + col]->setBounds( r.removeFromLeft( colW ).reduced( 2, 2 ) );
            }
        }

        area.removeFromBottom( pad );

        // Middle split: Left = 4x4 Pads + Touch Strip | Right = 4 Knobs + 4 CV/Gate Outputs
        const int leftWidth = area.getWidth() * 54 / 100;
        auto leftCard = area.removeFromLeft( leftWidth );
        cardBounds_[2] = leftCard;
        {
            auto l = leftCard.reduced( 6, 6 );
            auto stripArea = l.removeFromBottom( 42 );
            auto stripHdr = stripArea.removeFromTop( 16 );
            stripReadout_.setBounds( stripHdr.removeFromRight( 80 ) );
            stripTitle_.setBounds( stripHdr );
            touchStrip_->setBounds( stripArea );

            l.removeFromBottom( 6 );

            const int padRowH = l.getHeight() / 4;
            for( int row = 0; row < 4; ++row )
            {
                auto r = l.removeFromTop( padRowH );
                const int padColW = r.getWidth() / 4;
                for( int col = 0; col < 4; ++col )
                    pads_[row * 4 + col]->setBounds( r.removeFromLeft( padColW ).reduced( 3, 3 ) );
            }
        }

        area.removeFromLeft( pad );

        // Right column: Top = 4 Rotary Knobs | Bottom = 4 CV/Gate Output readout tiles
        const int knobsH = area.getHeight() * 48 / 100;
        auto knobsCard = area.removeFromTop( knobsH );
        cardBounds_[3] = knobsCard;
        {
            auto k = knobsCard.reduced( 6, 6 );
            const int kw = k.getWidth() / 4;
            for( int i = 0; i < 4; ++i )
            {
                auto slot = k.removeFromLeft( kw ).reduced( 3, 0 );
                knobLabels_[i]->setBounds( slot.removeFromTop( 16 ) );
                knobValues_[i]->setBounds( slot.removeFromBottom( 16 ) );
                knobs_[i]->setBounds( slot );
            }
        }

        area.removeFromTop( pad );

        auto cvOutCard = area;
        cardBounds_[4] = cvOutCard;
        {
            auto o = cvOutCard.reduced( 6, 6 );
            const int rowH = o.getHeight() / 2;
            for( int row = 0; row < 2; ++row )
            {
                auto r = o.removeFromTop( rowH );
                const int colW = r.getWidth() / 2;
                for( int col = 0; col < 2; ++col )
                    cvOutputs_[row * 2 + col]->setBounds( r.removeFromLeft( colW ).reduced( 3, 3 ) );
            }
        }
    }
} // namespace kick_ui

#endif // SIGNALHUB_ENABLE_BRIDGE
