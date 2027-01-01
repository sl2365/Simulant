#pragma once

#include <JuceHeader.h>
#include "SharedThemeStore.h"
#include "SimulantSequencer.h"
#include "TemplateEnvelope.h"
#include "SequencerTrigger.h"
#include "SimulantModules.h"
#include "SimulantMediaDisplay.h"
#include "SimulantRouting.h"
#include "SimulantSidechain.h"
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

class SimulantAudioProcessor final : public juce::AudioProcessor, private juce::Timer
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
    // Global live theme, shared by every editor, independent of host/preset state.
    templateTheme::Palette& componentPalette() noexcept { return sharedTheme().palette; }
    juce::File& componentThemeFile() noexcept { return sharedTheme().association; }
    const juce::File& componentThemeSettings() const noexcept { return sharedTheme().settings; }
    void componentThemeChanged() { sharedTheme().changed(); }
    void flushComponentTheme() { sharedTheme().flush(); }
    void serviceComponentTheme(bool forcePoll=false) { sharedTheme().service(forcePoll); }
    std::uint64_t componentThemeRevision() const noexcept { return sharedTheme().revision(); }
    bool isMidiLearnTarget(const juce::String& id) const;
    void nudgeSequencerPattern(bool gates, int displacement, int bank = 0);
    static juce::Array<juce::File> listUserSequences();
    int getSelectedWaveform(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedWaveforms[static_cast<size_t>(bank)]; }
    juce::File getSelectedUserSequence(int bank = 0) const { const juce::ScopedLock lock(midiStateLock); return selectedUserSequences[static_cast<size_t>(bank)]; }
    void selectWaveform(int index, bool force = false, int bank = 0);
    bool selectUserSequence(const juce::File&, bool force = false, int bank = 0);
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
    static juce::String sidechainParameterId(std::size_t module,const char* field)
    { return "routing_sc_" + juce::String(static_cast<int>(module)) + "_" + field; }
    static juce::StringArray sidechainChoices(std::size_t module);
    bool isRoutingParallel() const noexcept { return routingParallel && routingParallel->load(std::memory_order_relaxed)>=.5f; }
    bool hasSidechainInput() const noexcept { return sidechainAvailable.load(std::memory_order_relaxed); }
    juce::AudioProcessorValueTreeState parameters;
    SimulantTransport transport;
    // Editor selection belongs to this live instance, not the recreated editor.
    std::atomic<std::size_t> editorSelectedModule{0};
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
    struct SequencerDisplaySteps { int sequence; int gate; };
    SequencerDisplaySteps getSequencerDisplaySteps(int bank) const noexcept
    {
        const auto snapshot = sequencerDisplaySteps.load(std::memory_order_relaxed);
        return { static_cast<int>((snapshot >> (6 * bank)) & 63u) - 1,
                 static_cast<int>((snapshot >> 18) & 63u) - 1 };
    }
    int assignedSequencerBank(int targetChoice) const noexcept;
    dca::targetOwnership::DropPlan planSequencerTargetDrop(int targetChoice, int bank) const noexcept;
    bool commitSequencerTargetDrop(int targetChoice, int bank, dca::targetOwnership::Location expectedOwner);
    void randomiseSequencerTargets(int bank);
    void removeSequencerTarget(int bank, int slot);
    bool addEnvelopeTarget(int choice);
    void removeEnvelopeTarget(int slot);
    bool isEnvelopeTargetAssigned(int choice) const noexcept;
    juce::Colour envelopeColour() const noexcept { return templateTheme::colour(sharedTheme().palette, templateTheme::envelopeTrace); }
    std::array<std::uint32_t, simulantfx::envelope::historySize> envelopeDisplay() const noexcept;
    bool isEnvelopeEffective() const noexcept
    {
        const auto stamp=lastProcessBlockMs.load(std::memory_order_relaxed);
        return !lastCallbackWasBypassed.load(std::memory_order_relaxed) && envEffective.load(std::memory_order_relaxed) && stamp!=0
            && juce::Time::getMillisecondCounter()-stamp<=250u;
    }
    bool isEnvelopeExternalSelected() const noexcept
    {
        const auto stamp = lastProcessBlockMs.load(std::memory_order_relaxed);
        if (stamp == 0 || juce::Time::getMillisecondCounter() - stamp > 250u
            || lastCallbackWasBypassed.load(std::memory_order_relaxed))
            return load(envControls[7]) >= 0.5f;
        return envExternalSelected.load(std::memory_order_relaxed);
    }
    bool isEnvelopeExternalAvailable() const noexcept { return envExternalAvailable.load(std::memory_order_relaxed); }
    juce::Colour sequencerColour(int bank) const noexcept
    { return templateTheme::colour(sharedTheme().palette, templateTheme::sequencerRole(bank)); }
    std::optional<float> getSequencerAnimatedNormalised(
        const juce::String& parameterId) const noexcept;

    std::optional<float> getSequencerAnimatedNormalised(int choice) const noexcept;
    struct TargetHighlights
    {
        simulantfx::sequencer::TargetLayout::Owners sequencerOwners {};
        std::array<bool, simulantfx::sequencer::targets.size()+1> envelopeOwners {};
    };
    TargetHighlights getTargetHighlights() const noexcept;

    int getEditorLowerPanelState() const noexcept { return editorLowerPanelState.load(std::memory_order_relaxed); }
    void setEditorLowerPanelState(int state) noexcept
    {
        if (state >= 0 && state < 4 * simulantfx::sequencer::bankCount)
            editorLowerPanelState.store(state, std::memory_order_relaxed);
    }

private:
    static templateTheme::SharedThemeStore& sharedTheme();
    std::atomic<int> instanceZoom { 100 };
    std::atomic<int> editorLowerPanelState { -1 };
    std::atomic<float> displayBpm { 120.0f };
    std::atomic<unsigned> playbackActions { 0 };
    static_assert(std::atomic<unsigned>::is_always_lock_free, "Playback action queue must be lock-free");
    static_assert(std::atomic<float>::is_always_lock_free, "Display tempo must be lock-free");
    void initialiseInterfaceState();
    void stripInstanceProperties(juce::ValueTree&);
    void dispatchMidiValue(const juce::String&, int);
    std::array<int, simulantfx::sequencer::bankCount> selectedWaveforms { 4, 4, 4 };
    std::array<juce::File, simulantfx::sequencer::bankCount> selectedUserSequences;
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
    static constexpr int stateSchemaVersion = 35;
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
        std::atomic<float>* sequencerDirectionMode = nullptr;
        std::atomic<float>* sequencerBipolar = nullptr;
        std::atomic<float>* sequencerUnipolarNegative = nullptr;
        std::atomic<float>* sequencerAttack = nullptr;
        std::atomic<float>* sequencerRelease = nullptr;
        std::atomic<float>* sequencerPeak = nullptr;
        std::atomic<float>* sequencerMove = nullptr;
        std::atomic<float>* sequencerGateShortLength = nullptr;
        std::atomic<float>* sequencerGateLongLength = nullptr;
        std::atomic<float>* sequencerGateAttack = nullptr;
        std::atomic<float>* sequencerGateRelease = nullptr;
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
        std::array<std::atomic<float>*, simulantfx::sequencer::targetSlotCount> sequencerTargetPhase {};
    } raw;
    std::array<ParameterPointers, simulantfx::sequencer::bankCount - 1> extraBanks {};
    std::atomic<float>* masterSequencerEnabled = nullptr;
    const ParameterPointers& bankPointers(int bank) const noexcept
    { return bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)]; }

    void bindParameterPointers();
    simulantfx::sequencer::TargetLayout sequencerTargetLayout() const noexcept;
    static bool validateSequencerTargetState(const juce::ValueTree&);
    void setSequencerTargetValue(const juce::String& id, float value);
    void setSavedParameterState(const juce::ValueTree&);
    static float load(const std::atomic<float>*) noexcept;
    bool isSequencerTargetAssigned(int targetChoice) const noexcept;
    float applySequencerFrames(int targetChoice, float baseValue,
        const std::array<simulantfx::sequencer::ModulationFrame, simulantfx::sequencer::bankCount>& frames) const noexcept;

    static float sanitiseSample(float sample, float limit) noexcept;

    using BankClock = dca::sequencerTrigger::Clock;
    dca::sequencerTrigger::MidiPhraseTracker midiPhrases;
    dca::sequencerTrigger::EnvelopeEdges envTriggerEdges;
    std::array<BankClock, simulantfx::sequencer::bankCount> bankClocks {};
    // Four six-bit fields (three banks and Gate); zero denotes no active step.
    std::atomic<std::uint32_t> lastProcessBlockMs { 0 };
    std::atomic<bool> lastCallbackWasBypassed { false };
    std::atomic<bool> pendingEnvelopeReset { false };
    std::atomic<std::uint32_t> sequencerDisplaySteps { 0 };
    std::array<simulantfx::sequencer::ModulationFrame, simulantfx::sequencer::bankCount> previousFrames {};
    simulantfx::sequencer::GateRouteEnvelopes sequencerGateEnvelopes;
    std::array<juce::RangedAudioParameter*, simulantfx::sequencer::targets.size()>
        sequencerTargetParameters {};
    std::array<int, simulantfx::sequencer::targets.size()> sequencerSelectorChoiceCounts {};
    // Audio-thread state; GUI reads only the atomic graph and status snapshots.
    simulantfx::envelope::Detector envDetector;
    std::array<std::atomic<float>*, 8> envControls {};
    std::array<std::atomic<float>*, simulantfx::envelope::slotCount> envChoices {}, envDepths {}, envEnabledSlots {};
    std::array<float, simulantfx::sequencer::targets.size()+1> envAmounts {};
    std::array<std::atomic<std::uint32_t>, simulantfx::envelope::historySize> envHistory {};
    std::atomic<unsigned> envHistoryWrite { 0 };
    std::atomic<bool> envEffective { false }, envExternalAvailable { false }, envExternalSelected { false };
    unsigned envHistoryCounter = 0;
    float envBlockLevel = 0.0f, envDetectedPeak = 0.0f;
    // Audio-thread-only cache; invalidated on processing reset/sample rate change.
    std::array<float, 5> envCoefficientSettings { -1000, -1, -1, -1, -1 };
    float envGain = 1, envAttackCoefficient = 0, envReleaseCoefficient = 0;
    float envHPCoefficient = 0, envLPCoefficient = 0;
    bool envLastExternal = false, envWasActive = false;
    void resetEnvelopeState() noexcept;
    mutable std::array<std::atomic<float>, simulantfx::sequencer::targets.size()>
        sequencerAnimatedNormalised {};

    double currentSampleRate = 44100.0;
    std::atomic<simulantfx::routing::Packed> requestedRouting { simulantfx::routing::factoryPacked };
    static_assert(std::atomic<simulantfx::routing::Packed>::is_always_lock_free,
                  "Routing requires lock-free 64-bit publication");
    simulantfx::routing::Transition routingTransition;
    std::atomic<float>* routingParallel=nullptr;
    std::atomic<float>* routingMain=nullptr;
    LinearSmoother routingMainFade;
    struct SCParameters { std::atomic<float>* mode=nullptr; std::atomic<float>* threshold=nullptr;
        std::atomic<float>* amount=nullptr; std::atomic<float>* attack=nullptr; std::atomic<float>* release=nullptr; };
    std::array<SCParameters,simulantfx::routing::count> sidechainParameters{};
    std::array<simulantfx::sidechain::Detector,simulantfx::routing::count> sidechainDetectors{};
    std::atomic<bool> sidechainAvailable{false};
    juce::AudioBuffer<float> sidechainScratch, parallelScratch;
    std::vector<float> moduleFadeScratch, parallelWeightScratch;
    std::vector<simulantfx::sidechain::Sample> sidechainEnvelopeScratch;
    void writeRoutingState(juce::ValueTree&) const;
    void restoreRoutingState(const juce::ValueTree&);
    juce::AudioBuffer<float> routingScratch;
    juce::AudioBuffer<float> transportScratch;
    std::vector<std::array<float, 3>> transportGateScratch;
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
    juce::ValueTree factoryParameterState;
    juce::Result completeCompatibleState(juce::ValueTree&, bool hostState);
    void ensureInitPreset() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SimulantAudioProcessor)
};
