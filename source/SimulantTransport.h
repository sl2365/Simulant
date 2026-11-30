#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "SimulantTransportGate.h"
#include "SimulantTransportCurves.h"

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
    void prepareToPlay(double sampleRate, int channels);
    void processBlock(juce::AudioBuffer<float>&, int blockOffset);
    static constexpr int continuousControlCount = 9;
    const std::atomic<float>* getContinuousControl(int index) const noexcept { return continuousControls[static_cast<size_t>(index)]; }
    void setContinuousControls(const std::array<float, continuousControlCount>& values) noexcept { modulatedControls = values; controlsSupplied = true; }
    void idle(const juce::AudioBuffer<float>&, int start, int count) noexcept;
    static void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout&);
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept;
    float getVisualPosition() const noexcept;
    MotionDirection getMotionDirection() const noexcept;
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
    static constexpr int numSyncDivisions = 14;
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
    float readCharacterSample (int channel, double delayInSamples) const noexcept;
    float nextFluxRandomUnit() noexcept;

    juce::AudioProcessor& host;
    juce::AudioProcessorValueTreeState& parameters;
    bool wasActive = false;
    std::array<std::atomic<float>*, continuousControlCount> continuousControls {};
    std::array<float, continuousControlCount> modulatedControls {};
    bool controlsSupplied = false;
    float continuousValue(int index) const noexcept { return controlsSupplied ? modulatedControls[static_cast<size_t>(index)] : continuousControls[static_cast<size_t>(index)]->load(); }
    std::atomic<float>* reversedValue = nullptr;
    std::atomic<float>* traceValue = nullptr;

    std::vector<std::vector<float>> tapeBuffer;
    int tapeBufferSize = 0;
    int writePosition = 0;
    double readPosition = 0.0;
    double currentSampleRate = 48000.0;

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
    std::vector<float> envelopeFilterStates;
    float currentEnvelopeFilterAmount = 0.0f;
    float currentEnvelopeVolumeGain = 1.0f;
    float currentPitchCurveMix = 1.0f;
    float envelopeEffectSmoothingAmount = 1.0f;

    float currentFluxVariation = 0.0f;
    float targetFluxVariation = 0.0f;
    float fluxVariationSmoothingAmount = 1.0f;
    int fluxTargetSamplesRemaining = 0;
    std::uint32_t fluxRandomState = 0x7f4a7c15u;

    MotionState motionState = MotionState::fullSpeed;
    float currentSpeed = 1.0f;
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
    std::atomic<MotionDirection> motionDirection { MotionDirection::inactive };
    std::atomic<float> currentBpm { 120.0f };
    std::array<std::atomic<float>, waveformSampleCount> waveformSamples {};
    std::atomic<MotionDirection> retriggerRequested { MotionDirection::inactive };
    std::atomic<bool> sequencerGateActive { false };
    std::atomic<int> currentSequencerStep { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulantTransport)
};
