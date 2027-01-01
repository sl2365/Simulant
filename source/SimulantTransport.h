#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "SimulantTransportGate.h"
#include "SimulantTransportCurves.h"
#include "SimulantStopPerformance.h"
#include "SimulantSidechain.h"

class SimulantTransport final : private juce::AudioProcessorValueTreeState::Listener
{
public:
    enum class MotionDirection
    {
        inactive,
        down,
        up
    };

    explicit SimulantTransport(juce::AudioProcessor& owner, juce::AudioProcessorValueTreeState& state);
    ~SimulantTransport() override;
    int getEditorPageState() const noexcept { return editorPageState.load(std::memory_order_relaxed); }
    void setEditorPageState(int value) noexcept { editorPageState.store(value, std::memory_order_relaxed); }
    void rememberEditorPageState(int value);
    void prepareToPlay(double sampleRate, int channels);
    void processBlock(juce::AudioBuffer<float>&, int blockOffset, const simulantfx::sidechain::Sample* externalGate=nullptr, bool externalFreeze=false);
    static constexpr int continuousControlCount = 14;
    const std::atomic<float>* getContinuousControl(int index) const noexcept { return continuousControls[static_cast<size_t>(index)]; }
    void setContinuousControls(const std::array<float, continuousControlCount>& values,const std::array<bool,continuousControlCount>& hard = {}) noexcept { modulatedControls = values; hardControls=hard; controlsSupplied = true; }
    void idle(const juce::AudioBuffer<float>&, int start, int count) noexcept;
    static void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout&);
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept;
    struct TravelDisplay { float position; bool manual; };
    TravelDisplay getTravelDisplay() const noexcept;
    float getVisualPosition() const noexcept;
    MotionDirection getMotionDirection() const noexcept;
    double getEnvelopeSampleRate() const noexcept { return envelopeDisplaySampleRate.load(std::memory_order_relaxed); }
    bool isFullSpeedMuteEnabled() const noexcept;
    bool isButtonDisplayReversed() const noexcept;
    bool isWaveformDisplayEnabled() const noexcept;
    bool isSequencerGateActive() const noexcept;
    bool isManualEngaged() const noexcept;
    void refreshManualGateAfterStateLoad() noexcept;
    void normaliseManualGateForSave(juce::ValueTree&) const;
    int getCurrentSequencerStep() const noexcept;
    void setFullSpeedMuteEnabled (bool enabled) noexcept;
    void setButtonDisplayReversed (bool reversed) noexcept;
    void setWaveformDisplayEnabled (bool enabled) noexcept;
    static constexpr int waveformSampleCount = 256;
    void copyWaveformSamples
        (std::array<float, waveformSampleCount>& destination) const noexcept;

    static float speedControlToSeconds (float controlValue) noexcept;
    static float syncDivisionToSeconds (int divisionIndex, float bpm) noexcept;
    static juce::String syncDivisionName (int divisionIndex);
    static juce::String sequencerResolutionName (int resolutionIndex);
    static constexpr int numSyncDivisions = static_cast<int>(simulantfx::transportTiming::transitionNames.size());
    static constexpr int numSequencerSteps = 64;
    static constexpr int numSequencerResolutions = 13;


private:
    void parameterChanged(const juce::String&, float) override;
    enum class MotionState
    {
        fullSpeed,
        slowing,
        stopped,
        speeding,
        reentering
    };


    void beginSlowdown (bool enabled);
    void beginSpeedup (bool enabled);
    void beginReentry();
    void advanceMotionState();
    void resetWaveformTrace (float speed, float position) noexcept;
    void recordWaveformTrace (float speed, float position) noexcept;
    float readTapeSample (int channel) const noexcept;
    float readTapeLag(int channel,double lag) const noexcept;
    float readCharacterSample (int channel, double delayInSamples) const noexcept;
    float nextFluxRandomUnit() noexcept;

    juce::AudioProcessor& host;
    juce::AudioProcessorValueTreeState& parameters;
    bool wasActive = false;
    std::array<std::atomic<float>*, continuousControlCount> continuousControls {};
    std::array<float, continuousControlCount> modulatedControls {};
    std::array<bool,continuousControlCount> hardControls{};
    bool controlsSupplied = false;
    float continuousValue(int index) const noexcept { return controlsSupplied ? modulatedControls[static_cast<size_t>(index)] : continuousControls[static_cast<size_t>(index)]->load(); }
    std::atomic<float>* reversedValue = nullptr;
    std::atomic<float>* traceValue = nullptr;

    std::vector<std::vector<float>> tapeBuffer;
    int tapeBufferSize = 0;
    int writePosition = 0;
    double readPosition = 0.0;
    double currentSampleRate = 48000.0;
    simulantfx::stopPerformance::Engine performance;
    std::atomic<float>* performanceMode=nullptr;
    std::atomic<float>* filterSlope=nullptr;
    std::atomic<double> envelopeDisplaySampleRate{48000.0};
    std::atomic<float>* performanceFree=nullptr;
    std::atomic<int> editorPageState{0};
    float manualSpeedSmooth=1.0f;
    float previousManualTarget=1.0f, manualPitchSmooth=1.0f;
    float performanceShapeSmooth=0.0f;
    std::size_t manualDirection=0;
    double performanceFreeSamples=0.0;
    double performanceFreePpq=0.0;
    int lastStopMode=0, modeFadeRemaining=0, modeFadeTotal=1;
    std::array<float,2> lastPitchOutput{}, modeFadeFrom{};

    std::vector<std::vector<float>> characterBuffer;
    int characterBufferSize = 0;
    int characterWritePosition = 0;
    double wowPhase = 0.0;
    double flutterPhase = 0.0;
    float currentDriveAmount = 0.0f;
    float currentWowAmount = 0.0f;
    float currentFlutterAmount = 0.0f;
    float currentFluxAmount = 0.0f;
    float currentMixAmount = 1.0f;
    float characterSmoothingAmount = 1.0f;
    std::vector<std::array<float,4>> envelopeFilterStates;
    float filterTwoPoleWeight=0.0f, filterFourPoleWeight=0.0f;
    float currentEnvelopeFilterAmount = 0.0f;
    float currentEnvelopeVolumeGain = 1.0f;
    float currentPitchCurveMix = 1.0f;
    float envelopeEffectSmoothingAmount = 1.0f;
    float speedSmoothingAmount = 1.0f;
    float currentTapeSpeedGain = 1.0f;

    float currentFluxVariation = 0.0f;
    float targetFluxVariation = 0.0f;
    float fluxVariationSmoothingAmount = 1.0f;
    int fluxTargetSamplesRemaining = 0;
    std::uint32_t fluxRandomState = 0x7f4a7c15u;

    MotionState motionState = MotionState::fullSpeed;
    float currentSpeed = 1.0f;
    float lastEffectiveSpeed = 1.0f;
    bool manualTraceActive = false;
    float transitionStartPosition = 0.0f;
    int transitionPosition = 0;
    int transitionLength = 1;
    int reentryPosition = 0;
    int reentryLength = 1;
    bool previousEngage = false;
    SimulantTransportGate manualGate;
    float currentMuteGain = 1.0f;
    float muteSmoothingAmount = 1.0f;

    std::atomic<float>* fullSpeedMuteParameterValue = nullptr;
    struct CurveValues {
        std::array<std::atomic<float>*, simulantfx::transportcurves::slots> x{}, y{}, shape{};
    };
    std::array<std::array<CurveValues,2>,3> curves{};
    int validTapeSamples = 0;
    std::array<std::atomic<float>*, numSequencerSteps> sequencerStepValues {};

    double freeSequencerSamplePosition = 0.0;
    bool previousHostPlaying = false;

    std::atomic<float> visualPosition { 0.0f };
    // Display-only smoothed manual travel; never used by the timed DSP.
    std::atomic<float> manualVisualPosition { 0.0f };
    std::atomic<MotionDirection> motionDirection { MotionDirection::inactive };
    std::atomic<float> currentBpm { 120.0f };
    std::array<std::atomic<float>, waveformSampleCount> waveformSamples {};
    std::atomic<MotionDirection> retriggerRequested { MotionDirection::inactive };
    std::atomic<bool> sequencerGateActive { false };
    std::atomic<int> currentSequencerStep { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulantTransport)
};
