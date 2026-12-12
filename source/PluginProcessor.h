#pragma once

#include <JuceHeader.h>
#include "ThemePalette.h"
#include "SimulantSequencer.h"
#include "SimulantModules.h"
#include "SimulantMediaDisplay.h"
#include "SimulantRouting.h"
#include "SimulantFoundation.h"
#include "SimulantTransport.h"
#include "SimulantTape.h"
#include "SimulantVinyl.h"
#include "SimulantVhs.h"
#include "SimulantMotion.h"
#include "SimulantWear.h"
#include "SimulantNoise.h"
#include "SimulantDigital.h"
#include "SimulantTone.h"
#include "SimulantDynamics.h"
#include "SimulantCreative.h"
#include "SimulantSpace.h"
#include "SimulantEcho.h"
#include <array>
#include <cstdint>
#include <optional>

class SimulantAudioProcessor final : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    SimulantAudioProcessor();
    ~SimulantAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Internal power is an ordinary automatable parameter, not the VST3
    // host bypass flag. JUCE supplies the separate native bypass parameter.
    // Keep CC capture in both audio callbacks, including host bypass.
    double getTailLengthSeconds() const override { return 270.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // MIDI learn is independent of preset state. All mapping edits and host
    // notifications run on the message thread; audio only captures CC bytes.
    int getInstanceZoom() const noexcept { return instanceZoom.load(); }
    void setInstanceZoom(int value) noexcept { instanceZoom.store(juce::jlimit(75, 300, value)); }
    void saveDefaultZoom() const;
    // Message-thread-only component palette, never serialized with host/preset state.
    templateTheme::Palette& componentPalette() noexcept { return componentColours; }
    juce::File& componentThemeFile() noexcept { return associatedThemeFile; }
    const juce::File& componentThemeSettings() const noexcept { return themeSettings; }
    bool isSequencerColourLocked() const noexcept { return colourLocked.load(); }
    void toggleSequencerColourLock();
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement);
    static juce::Array<juce::File> listUserSequences();
    int getSelectedWaveform() const noexcept { return selectedWaveform; }
    juce::File getSelectedUserSequence() const { return selectedUserSequence; }
    void selectWaveform(int index, bool force = false);
    bool selectUserSequence(const juce::File&, bool force = false);
    void armMidiLearn(const juce::String& id);
    void cancelMidiLearn();
    void clearMidiLearn(const juce::String& id);
    int getMidiLearnCC(const juce::String& id) const;
    juce::String getArmedMidiLearn() const
    {
        const juce::ScopedLock lock(midiStateLock);
        return midiArmedId;
    }
    bool isModuleEnabled(simulantfx::modules::Id id) const noexcept;
    std::uint32_t getVinylDisplayWord() const noexcept
    { return vinylDisplayWord.load(std::memory_order_relaxed); }
    // Last tempo sampled by the audio callback; safe for editor reads.
    double getCurrentBpm() const noexcept
    { return static_cast<double>(displayBpm.load(std::memory_order_relaxed)); }
    void requestPlaybackAction(unsigned action) noexcept { playbackActions.fetch_or(action, std::memory_order_relaxed); }
    void requestMediaDisplay(int slot) noexcept
    {
        for (std::size_t i=0;i<mediaHistories.size();++i)
            mediaHistories[i].setRequested(static_cast<int>(i)==slot);
    }
    const simulantfx::mediaDisplay::History& getMediaHistory(std::size_t i) const noexcept { return mediaHistories[i]; }
    void requestDynamicsDisplay(bool on) noexcept { dynamicsHistory.setRequested(on); }
    const simulantfx::dynamics::display::History& getDynamicsHistory() const noexcept { return dynamicsHistory; }
    simulantfx::routing::Order getRoutingOrder() const noexcept
    { return simulantfx::routing::unpack(requestedRouting.load(std::memory_order_relaxed)); }
    void setRoutingOrder(const simulantfx::routing::Order&);
    juce::AudioProcessorValueTreeState parameters;
    SimulantTransport transport;
    // Editor selection belongs to this live instance, not the recreated editor.
    std::size_t editorSelectedModule = 0;
    static juce::AudioProcessorValueTreeState::ParameterLayout
        createParameterLayout();
    static juce::File getDataDirectory();
    static juce::File getSettingsDirectory();
    static juce::File getPresetsDirectory();
    static juce::File getSequencesDirectory();
    juce::Result savePresetToFile(const juce::File&);
    juce::Result loadPresetFromFile(const juce::File&);
    juce::File getCurrentPresetFile() const;
    std::optional<float> getSavedParameterValue(
        const juce::String& parameterId) const;
    int getActiveSequencerStep() const noexcept
    {
        return activeSequencerStep.load(std::memory_order_relaxed);
    }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;

private:
    templateTheme::Palette componentColours = templateTheme::factoryPalette();
    juce::File associatedThemeFile, themeSettings;
    static constexpr std::array<const char*, 3> colourIds {{ "sequencerHue", "sequencerSaturation", "sequencerLuminance" }};
    std::atomic<int> instanceZoom { 100 };
    std::atomic<float> displayBpm { 120.0f };
    std::atomic<unsigned> playbackActions { 0 };
    static_assert(std::atomic<unsigned>::is_always_lock_free, "Playback action queue must be lock-free");
    static_assert(std::atomic<float>::is_always_lock_free, "Display tempo must be lock-free");
    std::array<std::atomic<float>, 3> defaultColour {};
    std::array<std::atomic<float>*, 3> colourValues {};
    std::atomic<bool> hasDefaultColour { false }, colourLocked { false }, colourMatches { false }, restoringColour { false };
    void initialiseInterfaceState();
    bool matchesDefaultColour() const noexcept;
    void parameterChanged(const juce::String&, float) override;
    void applyLockedColour(juce::ValueTree&);
    void dispatchMidiValue(const juce::String&, int);
    int selectedWaveform = -1;
    juce::File selectedUserSequence;
    static constexpr int midiCCCount = 120; // Channel-mode CCs 120–127 are reserved.
    std::array<std::atomic<std::uint64_t>, midiCCCount> midiIncoming {};
    // First captured position for a restored mapping, even if several CCs
    // arrive before the first timer update. Published before midiIncoming.
    static_assert(std::atomic<int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::array<std::atomic<int>, midiCCCount> midiFirstValue {};
    std::array<std::uint64_t, midiCCCount> midiConsumed {};
    // Mapping state is per processor instance, never shared on disk. Host state
    // callbacks can run outside the message thread; capture never takes this lock.
    mutable juce::CriticalSection midiStateLock;
    std::array<juce::String, midiCCCount> midiMapping {};
    // The audio producer acknowledges a restore before publishing fresh CCs.
    // Old pending events must not reach newly restored assignments.
    std::atomic<unsigned int> midiCaptureGeneration { 0 };
    std::atomic<unsigned int> midiCaptureAcknowledged { 0 };
    static_assert(std::atomic<unsigned int>::is_always_lock_free, "MIDI capture must be lock-free");
    std::atomic<std::uint64_t> midiLatest { 0 };
    std::atomic<bool> midiCaptureEnabled { false };
    std::uint64_t midiSerial = 0; // Audio thread only.
    std::uint64_t midiArmAfter = 0;
    std::uint64_t midiLastDrained = 0;
    juce::String midiArmedId;
    void captureMidiCC(const juce::MidiBuffer&) noexcept;
    void timerCallback() override;
    void updateMidiCapture();
    void writeMidiMappingsToState(juce::ValueTree&) const;
    void restoreMidiMappingsFromState(juce::ValueTree&);
    void notifyMidiMappingChanged();
    static constexpr int stateSchemaVersion = 29;
    static constexpr int channelCount = 2;
    using LinearSmoother = juce::SmoothedValue<
        float, juce::ValueSmoothingTypes::Linear>;

    struct ParameterPointers
    {
        std::array<std::atomic<float>*, simulantfx::modules::count> moduleEnabled {};
        std::array<std::atomic<float>*, simulantfx::tape::count> tapeControls {};
        std::array<std::atomic<float>*, simulantfx::vinyl::count> vinylControls {};
        std::array<std::atomic<float>*, simulantfx::vhs::count> vhsControls {};
        std::array<std::atomic<float>*, simulantfx::motion::count> motionControls {};
        std::array<std::atomic<float>*, simulantfx::wear::count> wearControls {};
        std::array<std::atomic<float>*, simulantfx::noise::count> noiseControls {};
        std::array<std::atomic<float>*, simulantfx::digital::count> digitalControls {};
        std::array<std::atomic<float>*, simulantfx::tone::count> toneControls {};
        std::array<std::atomic<float>*, simulantfx::dynamics::count> dynamicsControls {};
        std::array<std::atomic<float>*, simulantfx::creative::count> creativeControls {};
        std::array<std::atomic<float>*, simulantfx::space::count> spaceControls {};
        std::array<std::atomic<float>*, simulantfx::echo::count> echoControls {};
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* sequencerEnabled = nullptr;
        std::atomic<float>* sequencerHostSync = nullptr;
        std::atomic<float>* sequencerRate = nullptr;
        std::atomic<float>* sequencerStart = nullptr;
        std::atomic<float>* sequencerEnd = nullptr;
        std::atomic<float>* sequencerDirection = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateMode = nullptr;
        std::array<std::atomic<float>*, simulantfx::sequencer::stepCount>
            sequencerSteps {};
        std::array<std::atomic<float>*, simulantfx::sequencer::stepCount>
            sequencerGateSteps {};
        std::array<std::atomic<float>*, simulantfx::sequencer::targetSlotCount>
            sequencerTargets {};
        std::array<std::atomic<float>*, simulantfx::sequencer::targetSlotCount>
            sequencerTargetEnabled {};
        std::array<std::atomic<float>*, simulantfx::sequencer::targetSlotCount>
            sequencerTargetDepth {};
    } raw;

    void bindParameterPointers();
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    void snapshotSequencerTargets(bool enabled) noexcept;
    float sequencerModulatedValue(
        int targetChoice, float baseValue, float canonicalSequenceValue,
        bool bipolar, bool unipolarNegative) const noexcept;

    static float sanitiseSample(float sample, float limit) noexcept;

    std::atomic<int> activeSequencerStep { -1 };
    double sequencerFreePhase = 0.0;
    int sequencerHeldNotes = 0;
    bool sequencerOnceRunning = false;
    float previousSequencerCanonical = 1.0f;
    float sequencerGateGain = 1.0f;
    std::array<juce::RangedAudioParameter*, simulantfx::sequencer::targets.size()>
        sequencerTargetParameters {};
    simulantfx::foundation::TargetDepths<simulantfx::sequencer::targets.size()> targetDepths;
    mutable std::array<std::atomic<float>, simulantfx::sequencer::targets.size()>
        sequencerAnimatedNormalised {};

    double currentSampleRate = 44100.0;
    std::atomic<simulantfx::routing::Packed> requestedRouting { simulantfx::routing::factoryPacked };
    static_assert(std::atomic<simulantfx::routing::Packed>::is_always_lock_free,
                  "Routing requires lock-free 64-bit publication");
    simulantfx::routing::Transition routingTransition;
    void writeRoutingState(juce::ValueTree&) const;
    void restoreRoutingState(const juce::ValueTree&);
    juce::AudioBuffer<float> routingScratch;
    juce::AudioBuffer<float> transportScratch;
    std::vector<float> transportGateScratch;
    simulantfx::tape::Engine tape;
    LinearSmoother tapeFade;
    bool tapeAwake = false;
    simulantfx::vinyl::Engine vinyl;
    std::atomic<std::uint32_t> vinylDisplayWord { 0 };
    LinearSmoother vinylFade;
    bool vinylAwake = false;
    simulantfx::vhs::Engine vhs;
    LinearSmoother vhsFade;
    bool vhsAwake = false;
    simulantfx::motion::Engine motion;
    LinearSmoother motionFade;
    bool motionAwake = false;
    simulantfx::wear::Engine wear;
    LinearSmoother wearFade;
    bool wearAwake = false;
    simulantfx::noise::Engine noise;
    LinearSmoother noiseFade;
    bool noiseAwake = false;
    simulantfx::digital::Engine digital;
    LinearSmoother digitalFade;
    bool digitalAwake = false;
    simulantfx::tone::Engine tone;
    LinearSmoother toneFade;
    bool toneAwake = false;
    simulantfx::dynamics::Engine dynamics;
    simulantfx::dynamics::display::History dynamicsHistory;
    std::array<simulantfx::mediaDisplay::History,4> mediaHistories;
    LinearSmoother dynamicsFade;
    bool dynamicsAwake = false;
    simulantfx::creative::Engine creative;
    LinearSmoother creativeFade;
    bool creativeAwake = false;
    simulantfx::space::Engine space;
    LinearSmoother spaceFade;
    bool spaceAwake = false;
    simulantfx::echo::Engine echo;
    LinearSmoother echoFade;
    bool echoAwake = false;
    LinearSmoother transportFade;
    LinearSmoother mixValue;
    LinearSmoother outputGainValue;
    LinearSmoother bypassValue;

    mutable juce::CriticalSection savedParameterStateLock;
    juce::ValueTree savedParameterState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SimulantAudioProcessor)
};
