#include "SimulantTransport.h"
#include <cmath>

namespace
{
constexpr auto engageParameterId = "transport_engage";
constexpr auto upRetriggerParameterId = "transport_upRetrigger";
constexpr auto downRetriggerParameterId = "transport_downRetrigger";
constexpr auto triggerModeParameterId = "transport_triggerMode";
constexpr auto downEnabledParameterId = "transport_downEnabled";
constexpr auto upEnabledParameterId = "transport_upEnabled";
constexpr auto downSpeedParameterId = "transport_downSpeed";
constexpr auto upSpeedParameterId = "transport_upSpeed";
constexpr auto muteAtParameterId = "transport_muteAt";
constexpr auto fullSpeedMuteParameterId = "transport_fullSpeedMute";
constexpr auto timingModeParameterId = "transport_timingMode";
constexpr auto downSyncDivisionParameterId = "transport_downSyncDivision";
constexpr auto upSyncDivisionParameterId = "transport_upSyncDivision";
constexpr auto pitchCurveEnabledParameterId = "transport_pitchCurveEnabled";
constexpr auto filterCurveEnabledParameterId = "transport_filterCurveEnabled";
constexpr auto volumeCurveEnabledParameterId = "transport_volumeCurveEnabled";
constexpr auto pitchAmountParameterId = "transport_pitchAmount";
constexpr auto filterAmountParameterId = "transport_filterAmount";
constexpr auto volumeAmountParameterId = "transport_volumeAmount";
constexpr auto driveParameterId = "transport_drive";
constexpr auto wowParameterId = "transport_wow";
constexpr auto flutterParameterId = "transport_flutter";
constexpr auto fluxParameterId = "transport_flux";
constexpr auto mixParameterId = "transport_mix";
constexpr auto sequencerEnabledParameterId = "transport_sequencerEnabled";
constexpr auto sequencerClockModeParameterId = "transport_sequencerClockMode";
constexpr auto sequencerResolutionParameterId = "transport_sequencerResolution";
constexpr auto sequencerFreeRateParameterId = "transport_sequencerFreeRate";
constexpr auto sequencerStartParameterId = "transport_sequencerStart";
constexpr auto sequencerEndParameterId = "transport_sequencerEnd";
constexpr auto sequencerOffsetParameterId = "transport_sequencerOffset";

juce::String sequencerStepParameterId (int stepIndex)
{
    return "transport_seqStep" + juce::String (stepIndex + 1);
}

namespace tc = simulantfx::transportcurves;
namespace sp = simulantfx::stopPerformance;
juce::String curvePointParameterId(int target,int direction,int point,const char* axis)
{
    const char* names[] {"pitch","filter","volume"};
    return "transport_" + juce::String(names[target]) + (direction==0?"Down":"Up") + "Env" + juce::String(point+1) + axis;
}

juce::StringArray makeSyncDivisionNames()
{
    juce::StringArray names;
    for (const auto* name : simulantfx::transportTiming::transitionNames) names.add(name);
    return names;
}

juce::StringArray makeSequencerResolutionNames()
{
    return { "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T",
             "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/64T",
             "1/128" };
}


}

SimulantTransport::SimulantTransport(juce::AudioProcessor& owner, juce::AudioProcessorValueTreeState& state)
    : host(owner), parameters(state)
{
    continuousControls = { parameters.getRawParameterValue(muteAtParameterId), parameters.getRawParameterValue(filterAmountParameterId), parameters.getRawParameterValue(volumeAmountParameterId), parameters.getRawParameterValue(driveParameterId), parameters.getRawParameterValue(wowParameterId), parameters.getRawParameterValue(flutterParameterId), parameters.getRawParameterValue(fluxParameterId), parameters.getRawParameterValue(mixParameterId), parameters.getRawParameterValue(pitchAmountParameterId), parameters.getRawParameterValue("transport_manualSpeed"), parameters.getRawParameterValue("transport_performanceShape"), parameters.getRawParameterValue("transport_slice"), parameters.getRawParameterValue("transport_sliceMs"), parameters.getRawParameterValue("transport_loopHold") };
    performanceMode=parameters.getRawParameterValue("transport_stopMode");
    filterSlope=parameters.getRawParameterValue("transport_filterSlope");
    performanceFree=parameters.getRawParameterValue("transport_loopFree");
    fullSpeedMuteParameterValue = parameters.getRawParameterValue(fullSpeedMuteParameterId);
    reversedValue = parameters.getRawParameterValue("transport_reverseDisplay");
    traceValue = parameters.getRawParameterValue("transport_traceDisplay");
    for (auto& sample : waveformSamples)
        sample.store (1.0f, std::memory_order_relaxed);

    for(int target=0;target<3;++target)
        for(int direction=0;direction<2;++direction)
            for(int point=0;point<tc::slots;++point)
            {
                auto& c=curves[static_cast<size_t>(target)][static_cast<size_t>(direction)];
                const auto i=static_cast<size_t>(point);
                if(point<tc::internalPoints)
                {
                    c.x[i]=parameters.getRawParameterValue(curvePointParameterId(target,direction,point,"X"));
                    c.y[i]=parameters.getRawParameterValue(curvePointParameterId(target,direction,point,"Y"));
                }
                c.shape[i]=parameters.getRawParameterValue(curvePointParameterId(target,direction,point,"Shape"));
            }

    for (int step = 0; step < numSequencerSteps; ++step)
        sequencerStepValues[static_cast<size_t> (step)]
            = parameters.getRawParameterValue (sequencerStepParameterId (step));
    parameters.addParameterListener(engageParameterId, this);
    parameters.addParameterListener(upRetriggerParameterId, this);
    parameters.addParameterListener(downRetriggerParameterId, this);
}

SimulantTransport::~SimulantTransport()
{
    parameters.removeParameterListener(engageParameterId, this);
    parameters.removeParameterListener(upRetriggerParameterId, this);
    parameters.removeParameterListener(downRetriggerParameterId, this);
}

void SimulantTransport::rememberEditorPageState(int value)
{
    if (editorPageState.exchange(value,std::memory_order_relaxed)!=value)
        host.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void SimulantTransport::parameterChanged(const juce::String& id, float value)
{
    if (id == engageParameterId)
    {
        if (value < 0.5f)
            manualGate.manualReleased();
        return;
    }
    if (value >= 0.5f)
        retriggerRequested.store(id == upRetriggerParameterId ? MotionDirection::up : MotionDirection::down,
                                 std::memory_order_release);
}

void SimulantTransport::addParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{

    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { engageParameterId, 1 }, "Transport Start / Stop", false));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { upRetriggerParameterId, 1 }, "Transport Start Retrigger", false));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { downRetriggerParameterId, 1 }, "Transport Stop Retrigger", false));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { triggerModeParameterId, 1 }, "Transport Button Mode",
                 juce::StringArray { "Momentary", "Toggle" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { downEnabledParameterId, 1 }, "Transport Stop Enabled", true));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { upEnabledParameterId, 1 }, "Transport Start Enabled", true));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { downSpeedParameterId, 1 }, "Transport Stop Speed",
                 juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.20f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { upSpeedParameterId, 1 }, "Transport Start Speed",
                 juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.20f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { muteAtParameterId, 1 }, "Transport Mute At",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { fullSpeedMuteParameterId, 1 },
                 "Transport Full Speed Mute", false));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { timingModeParameterId, 1 }, "Transport Timing Mode",
                 juce::StringArray { "Free", "Sync" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { downSyncDivisionParameterId, 1 }, "Transport Stop Sync Division",
                 makeSyncDivisionNames(), 5));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { upSyncDivisionParameterId, 1 }, "Transport Start Sync Division",
                 makeSyncDivisionNames(), 5));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { pitchCurveEnabledParameterId, 1 },
                 "Transport Speed Curve Enabled", true));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { filterCurveEnabledParameterId, 1 },
                 "Transport Filter Curve Enabled", false));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { volumeCurveEnabledParameterId, 1 },
                 "Transport Volume Curve Enabled", false));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { pitchAmountParameterId, 1 }, "Transport Speed Amount",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { filterAmountParameterId, 1 }, "Transport Filter Amount",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { volumeAmountParameterId, 1 }, "Transport Volume Amount",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { driveParameterId, 1 }, "Transport Drive",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { wowParameterId, 1 }, "Transport Wow",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { flutterParameterId, 1 }, "Transport Flutter",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { fluxParameterId, 1 }, "Transport Flux",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 0.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { mixParameterId, 1 }, "Transport Mix",
                 juce::NormalisableRange<float> { 0.0f, 100.0f, 1.0f }, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterBool>
                (juce::ParameterID { sequencerEnabledParameterId, 1 },
                 "Transport Sequencer Enabled", false));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { sequencerClockModeParameterId, 1 },
                 "Transport Sequencer Clock", juce::StringArray { "Sync", "Free" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice>
                (juce::ParameterID { sequencerResolutionParameterId, 1 },
                 "Transport Sequencer Resolution", makeSequencerResolutionNames(), 6));
    layout.add (std::make_unique<juce::AudioParameterFloat>
                (juce::ParameterID { sequencerFreeRateParameterId, 1 },
                 "Transport Sequencer Free Rate",
                 juce::NormalisableRange<float> { 25.0f, 2000.0f, 1.0f, 0.45f },
                 125.0f));
    layout.add (std::make_unique<juce::AudioParameterInt>
                (juce::ParameterID { sequencerStartParameterId, 1 },
                 "Transport Sequencer Begin", 1, numSequencerSteps, 1));
    layout.add (std::make_unique<juce::AudioParameterInt>
                (juce::ParameterID { sequencerEndParameterId, 1 },
                 "Transport Sequencer End", 1, numSequencerSteps, numSequencerSteps));
    layout.add (std::make_unique<juce::AudioParameterInt>
                (juce::ParameterID { sequencerOffsetParameterId, 1 },
                 "Transport Sequencer Offset", 0, numSequencerSteps - 1, 0));

    for (int step = 0; step < numSequencerSteps; ++step)
        layout.add (std::make_unique<juce::AudioParameterBool>
                    (juce::ParameterID { sequencerStepParameterId (step), 1 },
                     "Transport Sequencer Step " + juce::String (step + 1), false));

    const char* names[] {"Speed","Filter","Volume"};
    for(int target=0;target<3;++target)
        for(int direction=0;direction<2;++direction)
            for(int point=0;point<tc::slots;++point)
            {
                const auto name=juce::String(names[target])+(direction==0?" Stop":" Start")+" Point "+juce::String(point+1);
                const auto add=[&](const char* axis,float lo,float hi,float initial)
                {
                    layout.add(std::make_unique<juce::AudioParameterFloat>(
                        juce::ParameterID{curvePointParameterId(target,direction,point,axis),1},
                        name+" "+axis,juce::NormalisableRange<float>{lo,hi},initial));
                };
                if(point<tc::internalPoints)
                {
                    add("X",-1.0f,1.0f,tc::defaultX(point));
                    add("Y",0.0f,1.0f,tc::defaultY(target,point));
                }
                add("Shape",-1.0f,1.0f,0.0f);
            }

    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_reverseDisplay", 1}, "Transport Reverse Display", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_traceDisplay", 1}, "Transport Trace Display", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"transport_manualSpeed",1},
        "TapeStop Position",juce::NormalisableRange<float>{0.0f,100.0f},100.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_manualLock",1},"TapeStop Speed Lock",false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"transport_stopMode",1},
        "TapeStop Mode",juce::StringArray{"Classic","Loop","Modern"},0));
    juce::StringArray sliceNames;
    for (const auto* name: sp::names) sliceNames.add(name);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"transport_slice",1},
        "TapeStop Slice Length",sliceNames,5));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_loopFree",1},"TapeStop Free Slice",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_loopHold",1},"TapeStop Loop Hold",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"transport_holdToggle",1},"TapeStop Hold Toggle",true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"transport_sliceMs",1},"TapeStop Slice Time",
        juce::NormalisableRange<float>{10.0f,12000.0f,0.1f,0.35f},250.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"transport_performanceShape",1},
        "TapeStop Shape",juce::NormalisableRange<float>{-100.0f,100.0f},0.0f));
}

float SimulantTransport::speedControlToSeconds (float controlValue) noexcept
{
    return simulantfx::transportTiming::secondsFromControl(controlValue);
}

float SimulantTransport::syncDivisionToSeconds (int divisionIndex,
                                                         float bpm) noexcept
{
    const auto safeIndex = juce::jlimit (0, numSyncDivisions - 1, divisionIndex);
    const auto safeBpm = juce::jlimit (20.0f, 400.0f, bpm);
    return (60.0f / safeBpm) * simulantfx::transportTiming::transitionBeats[static_cast<std::size_t>(safeIndex)];
}

juce::String SimulantTransport::syncDivisionName (int divisionIndex)
{
    return makeSyncDivisionNames()[juce::jlimit (0, numSyncDivisions - 1, divisionIndex)];
}

juce::String SimulantTransport::sequencerResolutionName (int resolutionIndex)
{
    return makeSequencerResolutionNames()
        [juce::jlimit (0, numSequencerResolutions - 1, resolutionIndex)];
}

void SimulantTransport::prepareToPlay (double sampleRate, int channels)
{
    wasActive = false;
    controlsSupplied = false; hardControls.fill(false);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    envelopeDisplaySampleRate.store(currentSampleRate,std::memory_order_relaxed);
    tapeBufferSize = juce::jmax (2, juce::roundToInt (currentSampleRate * sp::maxSliceHistorySeconds) + 2);
    performance.prepare(currentSampleRate);
    lastStopMode=0; modeFadeRemaining=0;
    modeFadeTotal=juce::jmax(1,juce::roundToInt(currentSampleRate*.005));
    lastPitchOutput={}; modeFadeFrom={};
    manualSpeedSmooth=previousManualTarget=manualPitchSmooth=1.0f;
    performanceShapeSmooth=0.0f;
    manualDirection=0; performanceFreeSamples=0.0;
    performanceFreePpq=0.0;
    tapeBuffer.assign (static_cast<size_t> (juce::jmax (1, channels)),
                       std::vector<float> (static_cast<size_t> (tapeBufferSize), 0.0f));
    characterBufferSize = juce::jmax (2, juce::roundToInt (currentSampleRate * 0.030));
    characterBuffer.assign
        (static_cast<size_t> (juce::jmax (1, channels)),
         std::vector<float> (static_cast<size_t> (characterBufferSize), 0.0f));
    envelopeFilterStates.assign
        (static_cast<size_t> (juce::jmax (1, channels)), std::array<float,4>{});
    const int initialSlope=juce::roundToInt(filterSlope->load());
    filterTwoPoleWeight=initialSlope==1?1.0f:0.0f;
    filterFourPoleWeight=initialSlope==2?1.0f:0.0f;

    writePosition = 0;
    validTapeSamples = 0;
    readPosition = 0.0;
    characterWritePosition = 0;
    wowPhase = 0.0;
    flutterPhase = 0.0;
    currentFluxVariation = 0.0f;
    targetFluxVariation = 0.0f;
    fluxTargetSamplesRemaining = 0;
    fluxRandomState = 0x7f4a7c15u;
    motionState = MotionState::fullSpeed;
    currentSpeed = 1.0f;
    transitionStartPosition = 0.0f;
    transitionPosition = 0;
    transitionLength = 1;
    reentryPosition = 0;
    reentryLength = juce::jmax (1, juce::roundToInt (currentSampleRate * 0.020));
    previousEngage = false;
    refreshManualGateAfterStateLoad();
    previousHostPlaying = false;
    freeSequencerSamplePosition = 0.0;
    currentMuteGain = isFullSpeedMuteEnabled() ? 0.0f : 1.0f;
    muteSmoothingAmount = 1.0f - std::exp (-1.0f
                                           / static_cast<float> (currentSampleRate * 0.005));
    characterSmoothingAmount = 1.0f - std::exp
                               (-1.0f / static_cast<float> (currentSampleRate * 0.020));
    envelopeEffectSmoothingAmount = 1.0f - std::exp
                                    (-1.0f / static_cast<float>
                                                  (currentSampleRate * 0.005));
    // Restore the proven 5 ms time constant for signed speed changes.
    speedSmoothingAmount=envelopeEffectSmoothingAmount;
    currentTapeSpeedGain=1.0f;
    lastEffectiveSpeed=1.0f;
    manualTraceActive=false;
    currentEnvelopeFilterAmount = 0.0f;
    currentEnvelopeVolumeGain = 1.0f;
    currentPitchCurveMix = parameters.getRawParameterValue
                           (pitchCurveEnabledParameterId)->load() >= 0.5f ? 1.0f : 0.0f;
    fluxVariationSmoothingAmount = 1.0f - std::exp
                                   (-1.0f / static_cast<float> (currentSampleRate * 0.008));
    currentDriveAmount = parameters.getRawParameterValue (driveParameterId)->load() / 100.0f;
    currentWowAmount = parameters.getRawParameterValue (wowParameterId)->load() / 100.0f;
    currentFlutterAmount = parameters.getRawParameterValue (flutterParameterId)->load() / 100.0f;
    currentFluxAmount = parameters.getRawParameterValue (fluxParameterId)->load() / 100.0f;
    currentMixAmount = parameters.getRawParameterValue (mixParameterId)->load() / 100.0f;
    visualPosition.store (0.0f, std::memory_order_relaxed);
    manualVisualPosition.store (0.0f, std::memory_order_relaxed);
    motionDirection.store (MotionDirection::inactive, std::memory_order_relaxed);
    currentBpm.store (120.0f, std::memory_order_relaxed);
    retriggerRequested.store(MotionDirection::inactive, std::memory_order_relaxed);

    sequencerGateActive.store (false, std::memory_order_relaxed);
    currentSequencerStep.store (-1, std::memory_order_relaxed);
    for (auto& sample : waveformSamples)
        sample.store (1.0f, std::memory_order_relaxed);
}

void SimulantTransport::beginSlowdown (bool enabled)
{
    const auto startPosition = visualPosition.load (std::memory_order_relaxed);
    resetWaveformTrace (lastEffectiveSpeed, startPosition);

    if (! enabled)
    {
        motionState = MotionState::stopped;
        currentSpeed = 0.0f;
        visualPosition.store (1.0f, std::memory_order_relaxed);
        motionDirection.store (MotionDirection::inactive, std::memory_order_relaxed);
        recordWaveformTrace (0.0f, 1.0f);
        return;
    }

    transitionStartPosition = startPosition;
    transitionPosition = 0;

    const auto isSynced = parameters.getRawParameterValue (timingModeParameterId)->load() >= 0.5f;
    const auto durationSeconds = isSynced
                                     ? syncDivisionToSeconds
                                           (juce::roundToInt (parameters.getRawParameterValue
                                               (downSyncDivisionParameterId)->load()),
                                            currentBpm.load (std::memory_order_relaxed))
                                     : speedControlToSeconds
                                           (parameters.getRawParameterValue
                                               (downSpeedParameterId)->load());
    const auto fullLength = durationSeconds * currentSampleRate;
    transitionLength = juce::jmax
                       (1, juce::roundToInt
                               (fullLength * (1.0f - transitionStartPosition)));
    motionState = MotionState::slowing;
    motionDirection.store (MotionDirection::down, std::memory_order_relaxed);
}

void SimulantTransport::beginSpeedup (bool enabled)
{
    const auto startPosition = visualPosition.load (std::memory_order_relaxed);
    resetWaveformTrace (lastEffectiveSpeed, startPosition);

    if (! enabled)
    {
        motionState = MotionState::fullSpeed;
        currentSpeed = 1.0f;
        readPosition = static_cast<double> (writePosition);
        visualPosition.store (0.0f, std::memory_order_relaxed);
        motionDirection.store (MotionDirection::inactive, std::memory_order_relaxed);
        recordWaveformTrace (1.0f, 0.0f);
        return;
    }

    transitionStartPosition = startPosition;
    transitionPosition = 0;

    const auto isSynced = parameters.getRawParameterValue (timingModeParameterId)->load() >= 0.5f;
    const auto durationSeconds = isSynced
                                     ? syncDivisionToSeconds
                                           (juce::roundToInt (parameters.getRawParameterValue
                                               (upSyncDivisionParameterId)->load()),
                                            currentBpm.load (std::memory_order_relaxed))
                                     : speedControlToSeconds
                                           (parameters.getRawParameterValue
                                               (upSpeedParameterId)->load());
    const auto fullLength = durationSeconds * currentSampleRate;
    transitionLength = juce::jmax
                       (1, juce::roundToInt (fullLength * transitionStartPosition));
    motionState = MotionState::speeding;
    motionDirection.store (MotionDirection::up, std::memory_order_relaxed);
}

void SimulantTransport::beginReentry()
{
    // The speed reaches unity through the existing smoother while the
    // re-entry crossfade returns to the live timeline.
    reentryPosition = 0;
    motionState = MotionState::reentering;
    motionDirection.store (MotionDirection::inactive, std::memory_order_relaxed);
}

void SimulantTransport::advanceMotionState()
{
    switch (motionState)
    {
        case MotionState::slowing:
        {
            ++transitionPosition;
            const auto progress = juce::jlimit (0.0f, 1.0f,
                                                static_cast<float> (transitionPosition)
                                                    / static_cast<float> (transitionLength));
            const auto position = transitionStartPosition
                                  + (1.0f - transitionStartPosition) * progress;
            visualPosition.store (position, std::memory_order_relaxed);

            if (transitionPosition >= transitionLength)
            {
                motionState = MotionState::stopped;
                visualPosition.store (1.0f, std::memory_order_relaxed);
                motionDirection.store (MotionDirection::inactive, std::memory_order_relaxed);
                recordWaveformTrace (lastEffectiveSpeed, 1.0f);
            }
            break;
        }

        case MotionState::speeding:
        {
            ++transitionPosition;
            const auto progress = juce::jlimit (0.0f, 1.0f,
                                                static_cast<float> (transitionPosition)
                                                    / static_cast<float> (transitionLength));
            const auto position = transitionStartPosition * (1.0f - progress);
            visualPosition.store (position, std::memory_order_relaxed);

            if (transitionPosition >= transitionLength)
            {
                recordWaveformTrace (lastEffectiveSpeed, 0.0f);
                beginReentry();
            }
            break;
        }

        case MotionState::reentering:
            ++reentryPosition;
            if (reentryPosition >= reentryLength)
            {
                motionState = MotionState::fullSpeed;
                currentSpeed = 1.0f;
                readPosition = static_cast<double> (writePosition);
                visualPosition.store (0.0f, std::memory_order_relaxed);
            }
            break;

        case MotionState::fullSpeed:
        case MotionState::stopped:
            break;
    }
}

float SimulantTransport::readTapeSample (int channel) const noexcept
{
    if (tapeBufferSize < 2 || channel < 0
        || channel >= static_cast<int> (tapeBuffer.size()))
        return 0.0f;

    const auto position = readPosition >= 0.0 ? readPosition
                                               : readPosition + tapeBufferSize;
    const auto first = static_cast<int> (position) % tapeBufferSize;
    const auto second = (first + 1) % tapeBufferSize;
    const auto fraction = static_cast<float> (position - std::floor (position));
    const auto& channelBuffer = tapeBuffer[static_cast<size_t> (channel)];

    return channelBuffer[static_cast<size_t> (first)]
           + fraction * (channelBuffer[static_cast<size_t> (second)]
                         - channelBuffer[static_cast<size_t> (first)]);
}

float SimulantTransport::readTapeLag(int channel,double lag) const noexcept
{
    double pos=static_cast<double>(writePosition)-lag;
    if (pos<0.0) pos+=static_cast<double>(tapeBufferSize);
    const auto first=static_cast<int>(pos);
    const auto next=(first+1)%tapeBufferSize;
    const auto f=static_cast<float>(pos-first);
    const auto& samples=tapeBuffer[static_cast<size_t>(channel)];
    return samples[static_cast<size_t>(first)]+(samples[static_cast<size_t>(next)]-samples[static_cast<size_t>(first)])*f;
}

float SimulantTransport::readCharacterSample (int channel,
                                                       double delayInSamples) const noexcept
{
    if (characterBufferSize < 2 || channel < 0
        || channel >= static_cast<int> (characterBuffer.size()))
        return 0.0f;

    auto position = static_cast<double> (characterWritePosition) - delayInSamples;
    while (position < 0.0)
        position += characterBufferSize;
    while (position >= characterBufferSize)
        position -= characterBufferSize;

    const auto first = static_cast<int> (position) % characterBufferSize;
    const auto second = (first + 1) % characterBufferSize;
    const auto fraction = static_cast<float> (position - std::floor (position));
    const auto& channelBuffer = characterBuffer[static_cast<size_t> (channel)];

    return channelBuffer[static_cast<size_t> (first)]
           + fraction * (channelBuffer[static_cast<size_t> (second)]
                         - channelBuffer[static_cast<size_t> (first)]);
}

float SimulantTransport::nextFluxRandomUnit() noexcept
{
    // A small deterministic xorshift generator avoids allocations and locks on
    // the real-time audio thread. The upper 24 bits are mapped to 0.0 ... 1.0.
    fluxRandomState ^= fluxRandomState << 13;
    fluxRandomState ^= fluxRandomState >> 17;
    fluxRandomState ^= fluxRandomState << 5;
    return static_cast<float> ((fluxRandomState >> 8) & 0x00ffffffu)
           / static_cast<float> (0x00ffffffu);
}

void SimulantTransport::resetWaveformTrace (float speed,
                                                     float position) noexcept
{
    if (! isWaveformDisplayEnabled())
        return;

    for (auto& sample : waveformSamples)
        sample.store (tc::missingTrace, std::memory_order_relaxed);

    recordWaveformTrace (speed, position);
}

void SimulantTransport::recordWaveformTrace (float speed,
                                                      float position) noexcept
{
    if (! isWaveformDisplayEnabled())
        return;

    const auto index = juce::jlimit
                       (0, waveformSampleCount - 1,
                        juce::roundToInt (juce::jlimit (0.0f, 1.0f, position)
                                          * static_cast<float>
                                              (waveformSampleCount - 1)));
    waveformSamples[static_cast<size_t> (index)].store
        (juce::jlimit (-1.0f, 2.0f, speed), std::memory_order_relaxed);
}

void SimulantTransport::processBlock (juce::AudioBuffer<float>& buffer,
                                               int blockOffset, const simulantfx::sidechain::Sample* externalGate, bool externalFreeze)
{
    juce::ScopedNoDenormals noDenormals;

    const auto inputChannels = juce::jmin(buffer.getNumChannels(), static_cast<int>(tapeBuffer.size()));

    if (inputChannels <= 0 || tapeBufferSize < 2 || tapeBuffer.empty()
        || characterBufferSize < 2 || characterBuffer.empty())
        return;

    wasActive = true;
    auto hostPlaying = false;
    auto hasPpqPosition = false;
    auto blockPpqPosition = 0.0;

    if (auto* playHead = host.getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
                if (std::isfinite(*bpm) && *bpm > 0.0)
                    currentBpm.store (juce::jlimit(20.0f, 400.0f, static_cast<float>(*bpm)), std::memory_order_relaxed);
            if (const auto ppq = position->getPpqPosition())
            {
                hasPpqPosition = std::isfinite(*ppq);
                blockPpqPosition = hasPpqPosition ? *ppq + blockOffset * static_cast<double>(currentBpm.load(std::memory_order_relaxed)) / (60.0 * currentSampleRate) : 0.0;
            }
            hostPlaying = position->getIsPlaying();
        }
    }

    const auto manualEngage = parameters.getRawParameterValue
                              (engageParameterId)->load() >= 0.5f;
    const auto downEnabled = parameters.getRawParameterValue (downEnabledParameterId)->load() >= 0.5f;
    const auto upEnabled = parameters.getRawParameterValue (upEnabledParameterId)->load() >= 0.5f;
    const auto muteAt = juce::jlimit (0.0f, 1.0f,
                                     continuousValue(0)
                                         / 100.0f);
    const auto fullSpeedMute = isFullSpeedMuteEnabled();
    const auto pitchCurveEnabled = parameters.getRawParameterValue
                                   (pitchCurveEnabledParameterId)->load() >= 0.5f;
    const auto filterCurveEnabled = parameters.getRawParameterValue
                                    (filterCurveEnabledParameterId)->load() >= 0.5f;
    const auto volumeCurveEnabled = parameters.getRawParameterValue
                                    (volumeCurveEnabledParameterId)->load() >= 0.5f;
    const auto pitchAmount = juce::jlimit(0.0f, 1.0f, continuousValue(8) / 100.0f);
    const auto filterAmount = juce::jlimit
                              (0.0f, 1.0f,
                               continuousValue(1) / 100.0f);
    const auto volumeAmount = juce::jlimit
                              (0.0f, 1.0f,
                               continuousValue(2) / 100.0f);
    const auto targetDriveAmount = juce::jlimit
                                   (0.0f, 1.0f,
                                    continuousValue(3)
                                        / 100.0f);
    const auto targetWowAmount = juce::jlimit
                                 (0.0f, 1.0f,
                                  continuousValue(4)
                                      / 100.0f);
    const auto targetFlutterAmount = juce::jlimit
                                     (0.0f, 1.0f,
                                      continuousValue(5) / 100.0f);
    const auto targetFluxAmount = juce::jlimit
                                  (0.0f, 1.0f,
                                   continuousValue(6) / 100.0f);
    const auto targetMixAmount = juce::jlimit
                                 (0.0f, 1.0f,
                                  continuousValue(7)
                                      / 100.0f);
    const auto captureWaveform = isWaveformDisplayEnabled();
    const auto manualTarget=juce::jlimit(0.0f,1.0f,continuousValue(9)*.01f);
    const auto shapeTarget=juce::jlimit(-1.0f,1.0f,continuousValue(10)*.01f);
    const int stopMode=juce::jlimit(0,2,juce::roundToInt(performanceMode->load()));
    const int slope=juce::jlimit(0,2,juce::roundToInt(filterSlope->load()));
    if (stopMode!=lastStopMode)
    {
        lastStopMode=stopMode;
        modeFadeFrom=lastPitchOutput;
        modeFadeRemaining=modeFadeTotal;
    }
    const auto slice=static_cast<size_t>(juce::jlimit(0,static_cast<int>(sp::divisions.size())-1,
        juce::roundToInt(continuousValue(11))));
    const double sliceBeats=sp::divisions[slice];
    const double ppqStep=static_cast<double>(currentBpm.load(std::memory_order_relaxed))/(60.0*currentSampleRate);
    const bool freeLoop=performanceFree->load()>=0.5f;
    const int sliceSamples=juce::jmax(2,juce::roundToInt(freeLoop ? continuousValue(12)*.001*currentSampleRate : sliceBeats/ppqStep));
    const int classicTapeCapacity=juce::jmax(2,juce::roundToInt(currentSampleRate*sp::classicHistorySeconds));
    const bool baseLoopHold=stopMode==sp::loop && continuousValue(13)>=0.5f;
    const auto sequencerEnabled = parameters.getRawParameterValue
                                  (sequencerEnabledParameterId)->load() >= 0.5f;
    const auto sequencerUsesFreeClock = parameters.getRawParameterValue
                                        (sequencerClockModeParameterId)->load() >= 0.5f;
    const auto sequencerResolution = juce::jlimit
        (0, numSequencerResolutions - 1,
         juce::roundToInt (parameters.getRawParameterValue
                               (sequencerResolutionParameterId)->load()));
    const auto sequencerFreeRateMs = juce::jlimit
        (25.0f, 2000.0f,
         parameters.getRawParameterValue (sequencerFreeRateParameterId)->load());
    const auto sequencerStart = juce::jlimit(1, numSequencerSteps,
        juce::roundToInt(parameters.getRawParameterValue(sequencerStartParameterId)->load()));
    const auto sequencerEnd = juce::jlimit(sequencerStart, numSequencerSteps,
        juce::roundToInt(parameters.getRawParameterValue(sequencerEndParameterId)->load()));
    const auto sequencerLength = sequencerEnd - sequencerStart + 1;
    const auto sequencerOffset = juce::jlimit
        (0, numSequencerSteps - 1,
         juce::roundToInt (parameters.getRawParameterValue
                               (sequencerOffsetParameterId)->load()));
    std::array<bool, numSequencerSteps> sequencerSteps {};
    for (int step = 0; step < numSequencerSteps; ++step)
    {
        const auto* value = sequencerStepValues[static_cast<size_t> (step)];
        sequencerSteps[static_cast<size_t> (step)]
            = value != nullptr && value->load() >= 0.5f;
    }

    const auto sequencerControlsPlay = sequencerEnabled && hostPlaying;
    const auto manualGateActive = manualGate.update(manualEngage, sequencerControlsPlay);
    static constexpr std::array<double, numSequencerResolutions>
        sequencerQuarterNoteLengths
        { 2.0, 4.0 / 3.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0,
          0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625,
          1.0 / 24.0, 0.03125 };

    if (! hostPlaying)
        freeSequencerSamplePosition = 0.0;
    else if (! previousHostPlaying)
        freeSequencerSamplePosition = 0.0;

    std::array<std::array<tc::Curve,2>,3> blockCurves{};
    for(int target=0;target<3;++target)
        for(int direction=0;direction<2;++direction)
        {
            const auto& c=curves[static_cast<size_t>(target)][static_cast<size_t>(direction)];
            std::array<float,tc::slots> x{},y{},shape{};
            for(int point=0;point<tc::slots;++point)
            {
                const auto i=static_cast<size_t>(point);
                x[i]=c.x[i]?c.x[i]->load(std::memory_order_relaxed):-1.0f;
                y[i]=c.y[i]?c.y[i]->load(std::memory_order_relaxed):tc::defaultY(target,point);
                shape[i]=c.shape[i]?c.shape[i]->load(std::memory_order_relaxed):0.0f;
            }
            blockCurves[static_cast<size_t>(target)][static_cast<size_t>(direction)]=tc::makeCurve(target,x,y,shape);
        }

    const auto retrigger = retriggerRequested.exchange(MotionDirection::inactive, std::memory_order_acq_rel);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const bool externalActive=externalGate && externalGate[sample].active;
        const bool loopHold=baseLoopHold || (stopMode==sp::loop && externalFreeze && externalActive);
        auto effectiveEngage = manualGateActive;

        if (sequencerControlsPlay)
        {
            double absoluteStep = 0.0;
            if (sequencerUsesFreeClock)
            {
                const auto stepSamples = juce::jmax
                    (1.0, currentSampleRate
                              * static_cast<double> (sequencerFreeRateMs) / 1000.0);
                absoluteStep = std::floor (freeSequencerSamplePosition / stepSamples);
            }
            else
            {
                const auto bpm = static_cast<double>
                                 (currentBpm.load (std::memory_order_relaxed));
                const auto samplePpq = hasPpqPosition
                                           ? blockPpqPosition
                                                 + static_cast<double> (sample) * bpm
                                                       / (60.0 * currentSampleRate)
                                           : freeSequencerSamplePosition * bpm
                                                 / (60.0 * currentSampleRate);
                absoluteStep = std::floor
                    (samplePpq
                     / sequencerQuarterNoteLengths
                           [static_cast<size_t> (sequencerResolution)]);
            }

            const auto rawStep = static_cast<std::int64_t> (absoluteStep);
            auto step = static_cast<int>
                ((rawStep + sequencerOffset) % static_cast<std::int64_t> (sequencerLength));
            if (step < 0)
                step += sequencerLength;
            step += sequencerStart - 1;
            currentSequencerStep.store (step, std::memory_order_relaxed);
            effectiveEngage = sequencerSteps[static_cast<size_t> (step)];
            sequencerGateActive.store (effectiveEngage, std::memory_order_relaxed);
        }
        else
        {
            currentSequencerStep.store (-1, std::memory_order_relaxed);
            sequencerGateActive.store (false, std::memory_order_relaxed);
        }

        effectiveEngage=effectiveEngage || (!externalFreeze && externalActive);
        // A manual directional retrigger overrides the current gate until its next edge.
        if (sample == 0 && retrigger != MotionDirection::inactive)
        {
            previousEngage = effectiveEngage;
            if (retrigger == MotionDirection::up)
            {
                beginSlowdown(false);
                beginSpeedup(upEnabled);
            }
            else
            {
                beginSpeedup(false);
                beginSlowdown(downEnabled);
            }
        }

        if (effectiveEngage != previousEngage)
        {
            if (effectiveEngage)
                beginSlowdown (downEnabled);
            else
                beginSpeedup (upEnabled);

            previousEngage = effectiveEngage;
        }

        currentDriveAmount += (targetDriveAmount - currentDriveAmount)
                              * (hardControls[3]?1.0f:characterSmoothingAmount);
        currentWowAmount += (targetWowAmount - currentWowAmount)
                            * (hardControls[4]?1.0f:characterSmoothingAmount);
        currentFlutterAmount += (targetFlutterAmount - currentFlutterAmount)
                                * (hardControls[5]?1.0f:characterSmoothingAmount);
        currentFluxAmount += (targetFluxAmount - currentFluxAmount)
                             * (hardControls[6]?1.0f:characterSmoothingAmount);
        currentMixAmount += (targetMixAmount - currentMixAmount)
                            * (hardControls[7]?1.0f:characterSmoothingAmount);

        for (int channel = 0; channel < inputChannels; ++channel)
            tapeBuffer[static_cast<size_t> (channel)][static_cast<size_t> (writePosition)]
                = buffer.getSample (channel, sample);
        if(validTapeSamples<tapeBufferSize) ++validTapeSamples;
        const float inputLeft=buffer.getSample(0,sample);
        const float inputRight=inputChannels>1?buffer.getSample(1,sample):inputLeft;
        performance.record(inputLeft,inputRight);
        if (manualTarget < previousManualTarget) manualDirection=0;
        else if (manualTarget > previousManualTarget) manualDirection=1;
        previousManualTarget=manualTarget;
        manualSpeedSmooth+=(manualTarget-manualSpeedSmooth)*envelopeEffectSmoothingAmount;
        if (std::abs(manualTarget-manualSpeedSmooth)<.00001f) manualSpeedSmooth=manualTarget;

        const auto reentryMix = motionState == MotionState::reentering
                                    ? juce::jlimit (0.0f, 1.0f,
                                                   static_cast<float> (reentryPosition)
                                                       / static_cast<float> (reentryLength))
                                    : 0.0f;

        const auto transitionPositionNow = visualPosition.load (std::memory_order_relaxed);
        performanceShapeSmooth+=(shapeTarget-performanceShapeSmooth)*envelopeEffectSmoothingAmount;
        if (std::abs(shapeTarget-performanceShapeSmooth)<.00001f) performanceShapeSmooth=shapeTarget;
        const auto shapedTravel=tc::shapedDepth(transitionPositionNow,performanceShapeSmooth);
        const auto fluxMotionActive = motionState == MotionState::slowing
                                      || motionState == MotionState::speeding
                                      || std::abs(manualTarget-manualSpeedSmooth)>.00001f;
        const auto curveMotionActive = motionState == MotionState::slowing
                                       || motionState == MotionState::stopped
                                       || motionState == MotionState::speeding;
        const size_t direction = motionState == MotionState::speeding ? 1u : 0u;
        const auto filterCurveAmount = curveMotionActive && filterCurveEnabled
            ? blockCurves[1][direction].evaluate(shapedTravel) : 0.0f;
        const auto volumeCurveAmount = curveMotionActive && volumeCurveEnabled
            ? blockCurves[2][direction].evaluate(shapedTravel) : 0.0f;

        const bool pitchPathEnabled = pitchCurveEnabled
            && (pitchAmount > 0.0f || targetFluxAmount > 0.0f || currentFluxAmount > 0.000001f);
        currentPitchCurveMix += ((pitchPathEnabled ? 1.0f : 0.0f)
                                 - currentPitchCurveMix)
                                * envelopeEffectSmoothingAmount;
        const auto targetPitchSpeed = curveMotionActive && pitchCurveEnabled
            ? tc::requestedSpeed(blockCurves[0][direction],transitionPositionNow,performanceShapeSmooth,pitchAmount) : 1.0f;
        currentSpeed += (targetPitchSpeed - currentSpeed) * speedSmoothingAmount;
        const float manualDepth=1.0f-manualSpeedSmooth;
        const bool manualActive=manualTarget<.99999f || manualDepth>.00001f;
        const float shapedManualDepth=tc::shapedDepth(manualDepth,performanceShapeSmooth);
        const float manualPitchTarget=manualActive && pitchCurveEnabled
            ? tc::requestedSpeed(blockCurves[0][manualDirection],manualDepth,performanceShapeSmooth,pitchAmount)
            : 1.0f;
        manualPitchSmooth+=(manualPitchTarget-manualPitchSmooth)*speedSmoothingAmount;
        if (!manualActive) manualPitchSmooth=1.0f;
        const float manualFilter=manualActive && filterCurveEnabled
            ? blockCurves[1][manualDirection].evaluate(shapedManualDepth)*filterAmount : 0.0f;
        const float manualVolume=manualActive && volumeCurveEnabled
            ? blockCurves[2][manualDirection].evaluate(shapedManualDepth)*volumeAmount : 0.0f;
        const auto targetEnvelopeFilterAmount = filterCurveEnabled
                                                     ? juce::jmax(filterCurveAmount * filterAmount,manualFilter) : 0.0f;
        const auto targetEnvelopeVolumeGain = volumeCurveEnabled
                                                  ? (1.0f - volumeCurveAmount * volumeAmount)*(1.0f-manualVolume)
                                                  : 1.0f;
        currentEnvelopeFilterAmount += (targetEnvelopeFilterAmount
                                        - currentEnvelopeFilterAmount)
                                       * envelopeEffectSmoothingAmount;
        currentEnvelopeVolumeGain += (targetEnvelopeVolumeGain
                                      - currentEnvelopeVolumeGain)
                                     * envelopeEffectSmoothingAmount;

        const auto targetTwoPole=slope==1?1.0f:0.0f;
        const auto targetFourPole=slope==2?1.0f:0.0f;
        filterTwoPoleWeight+=(targetTwoPole-filterTwoPoleWeight)*envelopeEffectSmoothingAmount;
        filterFourPoleWeight+=(targetFourPole-filterFourPoleWeight)*envelopeEffectSmoothingAmount;
        if (std::abs(targetTwoPole-filterTwoPoleWeight)<0.000001f) filterTwoPoleWeight=targetTwoPole;
        if (std::abs(targetFourPole-filterFourPoleWeight)<0.000001f) filterFourPoleWeight=targetFourPole;
        const auto filterCutoff = tc::filterCutoffForAttenuation(currentEnvelopeFilterAmount,currentSampleRate);
        const auto envelopeFilterCoefficient = 1.0f
                                               - std::exp
                                                 (-juce::MathConstants<float>::twoPi
                                                  * filterCutoff
                                                  / static_cast<float> (currentSampleRate));

        if (fluxMotionActive && currentFluxAmount > 0.000001f)
        {
            if (--fluxTargetSamplesRemaining <= 0)
            {
                const auto randomBipolar = nextFluxRandomUnit() * 2.0f - 1.0f;
                auto nextTarget = randomBipolar;
                const auto transitionDepth = std::sqrt
                                             (juce::jlimit (0.0f, 1.0f,
                                                            juce::jmax(transitionPositionNow,manualDepth)));
                const auto errorChance = 0.20f * currentFluxAmount
                                         * currentFluxAmount * transitionDepth;

                // Occasional negative excursions reproduce the short worn-tape
                // playback errors heard at the upper end of the reference control.
                if (nextFluxRandomUnit() < errorChance)
                    nextTarget -= 0.8f + 1.2f * nextFluxRandomUnit();

                targetFluxVariation = juce::jlimit (-2.25f, 1.25f, nextTarget);
                const auto intervalSeconds = 0.018f
                                             + 0.042f * nextFluxRandomUnit();
                fluxTargetSamplesRemaining = juce::jmax
                    (1, juce::roundToInt (currentSampleRate * intervalSeconds));
            }
        }
        else
        {
            targetFluxVariation = 0.0f;
            fluxTargetSamplesRemaining = 0;
        }

        currentFluxVariation += (targetFluxVariation - currentFluxVariation)
                                * fluxVariationSmoothingAmount;
        const auto fluxDepth = 0.20f + 0.80f
                               * std::sqrt (juce::jlimit (0.0f, 1.0f,
                                                         juce::jmax(transitionPositionNow,manualDepth)));
        const auto fluxSemitoneRange = 0.25f * currentFluxAmount
                                       + 3.50f * currentFluxAmount
                                                     * currentFluxAmount;
        const auto fluxPitchRatio = fluxMotionActive
                                        ? std::pow (2.0f,
                                                    currentFluxVariation * fluxDepth
                                                        * fluxSemitoneRange / 12.0f)
                                        : 1.0f;
        const auto wowDepthSamples = currentSampleRate * 0.008
                                     * static_cast<double> (currentWowAmount);
        const auto flutterDepthSamples = currentSampleRate * 0.001
                                         * static_cast<double> (currentFlutterAmount);
        const auto characterDelaySamples
            = currentSampleRate * 0.010
              + std::sin (wowPhase) * wowDepthSamples
              + std::sin (flutterPhase) * flutterDepthSamples;
        const auto characterMix = juce::jlimit
                                  (0.0f, 1.0f,
                                   juce::jmax (currentWowAmount, currentFlutterAmount));
        const auto muteApplies = motionState == MotionState::slowing
                                 || motionState == MotionState::stopped
                                 || motionState == MotionState::speeding;
        const auto muteAtThresholdReached = (muteApplies || manualActive)
                                            && juce::jmax(transitionPositionNow,manualDepth) >= muteAt;
        const auto fullSpeedShouldMute = fullSpeedMute
                                         && motionState == MotionState::fullSpeed && !manualActive && !loopHold;
        const auto targetMuteGain = muteAtThresholdReached || fullSpeedShouldMute
                                        ? 0.0f : 1.0f;
        currentMuteGain += (targetMuteGain - currentMuteGain) * muteSmoothingAmount;

        // Manual speed is unity-neutral and independent of the timed trigger.
        // The new modes also accept the existing timed pitch envelope.
        const bool timedPitch=motionState!=MotionState::fullSpeed && currentPitchCurveMix>.000001f;
        const auto timedSpeed=timedPitch?1.0f+(currentSpeed*fluxPitchRatio-1.0f)*currentPitchCurveMix:1.0f;
        const auto combinedSpeed=manualPitchSmooth*timedSpeed*(manualActive && !timedPitch ? fluxPitchRatio : 1.0f);
        // Keep the rhythmic reader active through unity crossings, including
        // overspeed and reverse, during the complete timed transition.
        const bool useRhythm=stopMode!=sp::classic && timedPitch && pitchPathEnabled && curveMotionActive;
        const bool requested=(manualActive && pitchCurveEnabled && pitchAmount>0.0f) || useRhythm || loopHold;
        const bool renderPerformance=requested || performance.active();
        if (renderPerformance)
        {
            // Absolute PPQ when supplied, a continuous BPM-based clock otherwise.
            const double position=hostPlaying && hasPpqPosition?blockPpqPosition+sample*ppqStep:performanceFreePpq;
            const auto cell=static_cast<std::int64_t>(std::floor(juce::jlimit(-1.0e12,1.0e12,freeLoop ? performanceFreeSamples/sliceSamples : position/sliceBeats)));
            performance.begin(stopMode,requested,combinedSpeed,sliceSamples,cell,freeLoop,validTapeSamples,tapeBufferSize);
        }

        const bool tapeActive=currentPitchCurveMix>0.000001f && motionState!=MotionState::fullSpeed;
        double nextReadLag=0.0;
        float tapeSpeed=1.0f;
        if (tapeActive)
        {
            auto readSpeed=currentSpeed;
            if (fluxMotionActive && currentFluxAmount>0.000001f)
                readSpeed=juce::jlimit(-1.0f,2.0f,readSpeed*fluxPitchRatio);
            double tapeLag=static_cast<double>(writePosition)-readPosition;
            if (tapeLag<0.0) tapeLag+=tapeBufferSize;
            nextReadLag=tc::nextLag(tapeLag,readSpeed,validTapeSamples,classicTapeCapacity);
            tapeSpeed=static_cast<float>(1.0+tapeLag-nextReadLag);
            currentTapeSpeedGain=tc::smoothStationaryGain(tapeSpeed,currentTapeSpeedGain,speedSmoothingAmount);
        }
        else currentTapeSpeedGain=1.0f;
        for (int channel = 0; channel < inputChannels; ++channel)
        {
            const auto input = buffer.getSample (channel, sample);
            auto wetOutput = input;

            if (currentPitchCurveMix > 0.000001f
                && motionState != MotionState::fullSpeed)
            {
                // Do not emit a stationary non-zero sample as DC; signed
                // reverse remains audible on the other side of zero.
                const auto tape = readTapeSample(channel)*currentTapeSpeedGain;
                const auto pitchOutput = motionState == MotionState::reentering
                                             ? tape * (1.0f - reentryMix)
                                                   + input * reentryMix
                                             : tape;
                wetOutput += (pitchOutput - wetOutput) * currentPitchCurveMix;
            }

            if (renderPerformance)
            {
                const auto alternate=performance.render(channel,input,[this,channel](double lag)
                { return readTapeLag(channel,lag); });
                const auto baseline=stopMode==sp::classic?wetOutput:input;
                // Use the original Classic renderer at unity; rhythmic modes
                // re-align to the dry timeline as their stop comes to an end.
                wetOutput=baseline+(alternate-baseline)*performance.blend();
            }
            else if (stopMode!=sp::classic)
                wetOutput=input;

            if (channel<2)
            {
                const auto ch=static_cast<std::size_t>(channel);
                if (modeFadeRemaining>0)
                {
                    const auto t=1.0f-static_cast<float>(modeFadeRemaining)/static_cast<float>(modeFadeTotal);
                    wetOutput=modeFadeFrom[ch]+(wetOutput-modeFadeFrom[ch])*t;
                }
                lastPitchOutput[ch]=wetOutput;
            }

            if (currentDriveAmount > 0.000001f)
            {
                const auto driveGain = 1.0f
                                       + 15.0f * currentDriveAmount
                                             * currentDriveAmount;
                const auto saturated = std::tanh (wetOutput * driveGain)
                                       / std::tanh (driveGain);
                wetOutput += (saturated - wetOutput) * currentDriveAmount;
            }

            characterBuffer[static_cast<size_t> (channel)]
                           [static_cast<size_t> (characterWritePosition)] = wetOutput;

            if (characterMix > 0.000001f)
            {
                const auto modulated = readCharacterSample
                                       (channel, characterDelaySamples);
                wetOutput += (modulated - wetOutput) * characterMix;
            }

            auto& envelopeFilterState = envelopeFilterStates
                                        [static_cast<size_t> (channel)];
            if (currentEnvelopeFilterAmount > 0.000001f)
            {
                wetOutput = tc::filterCascade(wetOutput,envelopeFilterState,envelopeFilterCoefficient,
                                              filterTwoPoleWeight,filterFourPoleWeight);
            }
            else
                envelopeFilterState.fill(wetOutput);

            wetOutput *= currentEnvelopeVolumeGain;

            const auto output = (input + (wetOutput - input) * currentMixAmount)
                                * currentMuteGain;
            buffer.setSample (channel, sample, output);
        }

        if (renderPerformance) performance.advance();
        const float achievedSpeed=renderPerformance && performance.blend()>=.5f
            ? performance.effectiveSpeed() : (stopMode==sp::classic && tapeActive ? tapeSpeed : 1.0f);
        lastEffectiveSpeed=achievedSpeed;
        const bool timedTrace=motionState==MotionState::slowing || motionState==MotionState::speeding;
        const bool manualTrace=manualActive && motionState==MotionState::fullSpeed;
        if (captureWaveform && manualTrace && !manualTraceActive)
            resetWaveformTrace(achievedSpeed,manualDepth);
        manualTraceActive=manualTrace;
        if (captureWaveform && (timedTrace || manualTrace))
            recordWaveformTrace(achievedSpeed,timedTrace?transitionPositionNow:manualDepth);
        if (modeFadeRemaining>0) --modeFadeRemaining;
        performanceFreePpq+=ppqStep;
        performanceFreeSamples+=1.0;
        characterWritePosition = (characterWritePosition + 1) % characterBufferSize;

        wowPhase += juce::MathConstants<double>::twoPi * 0.33 / currentSampleRate;
        flutterPhase += juce::MathConstants<double>::twoPi * 6.5 / currentSampleRate;
        if (wowPhase >= juce::MathConstants<double>::twoPi)
            wowPhase -= juce::MathConstants<double>::twoPi;
        if (flutterPhase >= juce::MathConstants<double>::twoPi)
            flutterPhase -= juce::MathConstants<double>::twoPi;

        if (tapeActive)
        {
            // Position relative to the next sample that will be written.
            readPosition=static_cast<double>(writePosition)+1.0-nextReadLag;
            if(readPosition<0.0) readPosition+=tapeBufferSize;
            if(readPosition>=tapeBufferSize) readPosition-=tapeBufferSize;
        }

        writePosition = (writePosition + 1) % tapeBufferSize;

        if (currentPitchCurveMix <= 0.000001f
            || motionState == MotionState::fullSpeed)
            readPosition = static_cast<double> (writePosition);

        advanceMotionState();

        if (hostPlaying)
            freeSequencerSamplePosition += 1.0;
    }

    // Publish the actual smoothed manual sweep once per block, without
    // altering the automatic travel state or its direction.
    manualVisualPosition.store (juce::jlimit (0.0f, 1.0f, 1.0f - manualSpeedSmooth),
                                std::memory_order_relaxed);
    previousHostPlaying = hostPlaying;
}

juce::AudioProcessorValueTreeState& SimulantTransport::getValueTreeState() noexcept
{
    return parameters;
}

SimulantTransport::TravelDisplay SimulantTransport::getTravelDisplay() const noexcept
{
    const auto manual = manualVisualPosition.load (std::memory_order_relaxed);
    // The single display marker follows manual travel until it returns to
    // neutral. Timed travel remains independent and becomes visible again.
    if (manual > 0.00001f)
        return { manual, true };
    return { getVisualPosition(), false };
}

float SimulantTransport::getVisualPosition() const noexcept
{
    return visualPosition.load (std::memory_order_relaxed);
}

SimulantTransport::MotionDirection
SimulantTransport::getMotionDirection() const noexcept
{
    return motionDirection.load (std::memory_order_relaxed);
}

bool SimulantTransport::isFullSpeedMuteEnabled() const noexcept
{
    return fullSpeedMuteParameterValue != nullptr
           && fullSpeedMuteParameterValue->load() >= 0.5f;
}

bool SimulantTransport::isButtonDisplayReversed() const noexcept
{
    return reversedValue != nullptr && reversedValue->load() >= 0.5f;
}

bool SimulantTransport::isWaveformDisplayEnabled() const noexcept
{
    return traceValue != nullptr && traceValue->load() >= 0.5f;
}

bool SimulantTransport::isManualEngaged() const noexcept
{
    const auto* requested = parameters.getRawParameterValue(engageParameterId);
    return manualGate.manualEngaged(requested != nullptr && requested->load() >= 0.5f);
}

void SimulantTransport::refreshManualGateAfterStateLoad() noexcept
{
    const auto* seq = parameters.getRawParameterValue(sequencerEnabledParameterId);
    const auto* requested = parameters.getRawParameterValue(engageParameterId);
    manualGate.restore(seq != nullptr && seq->load() >= 0.5f
                       && requested != nullptr && requested->load() >= 0.5f);
}

void SimulantTransport::normaliseManualGateForSave(juce::ValueTree& state) const
{
    if (parameters.getRawParameterValue("transport_holdToggle")->load()<.5f)
        for (int i=0;i<state.getNumChildren();++i)
            if (state.getChild(i).getProperty("id").toString()=="transport_loopHold")
                state.getChild(i).setProperty("value",0.0f,nullptr);
    // Save the effective manual state, not a suppressed raw latch. This edits
    // only the copied state, never the live parameter or audio-thread state.
    if (manualGate.manualEngaged(true))
        return;
    for (int index = 0; index < state.getNumChildren(); ++index)
    {
        auto child = state.getChild(index);
        if (child.getProperty("id").toString() == engageParameterId)
        {
            child.setProperty("value", 0.0f, nullptr);
            break;
        }
    }
}

bool SimulantTransport::isSequencerGateActive() const noexcept
{
    return sequencerGateActive.load (std::memory_order_relaxed);
}

int SimulantTransport::getCurrentSequencerStep() const noexcept
{
    return currentSequencerStep.load (std::memory_order_relaxed);
}

void SimulantTransport::setFullSpeedMuteEnabled (bool enabled) noexcept
{
    if (auto* parameter = parameters.getParameter (fullSpeedMuteParameterId))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (enabled ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
}

void SimulantTransport::setButtonDisplayReversed (bool reversed) noexcept
{
    if (auto* p = parameters.getParameter("transport_reverseDisplay")) { p->beginChangeGesture(); p->setValueNotifyingHost(reversed ? 1.0f : 0.0f); p->endChangeGesture(); }
}

void SimulantTransport::setWaveformDisplayEnabled (bool enabled) noexcept
{
    const auto previous = isWaveformDisplayEnabled();
    if (auto* p = parameters.getParameter("transport_traceDisplay")) { p->beginChangeGesture(); p->setValueNotifyingHost(enabled ? 1.0f : 0.0f); p->endChangeGesture(); }

    if (previous != enabled)
    {
        const auto position = visualPosition.load (std::memory_order_relaxed);

        for (auto& sample : waveformSamples)
            sample.store (enabled && position <= 0.0001f ? 1.0f : tc::missingTrace,
                          std::memory_order_relaxed);
    }
}

void SimulantTransport::copyWaveformSamples
    (std::array<float, waveformSampleCount>& destination) const noexcept
{
    if (! isWaveformDisplayEnabled())
    {
        destination.fill (0.0f);
        return;
    }

    for (int sample = 0; sample < waveformSampleCount; ++sample)
        destination[static_cast<size_t> (sample)]
            = waveformSamples[static_cast<size_t> (sample)].load
                (std::memory_order_relaxed);
}


void SimulantTransport::idle(const juce::AudioBuffer<float>& buffer, int start, int count) noexcept
{
    if (tapeBufferSize < 2 || characterBufferSize < 2) return;
    if (wasActive)
    {
        wasActive = false;
        performance.reset();
        modeFadeRemaining=0;
        lastStopMode=juce::roundToInt(performanceMode->load());
        manualSpeedSmooth=previousManualTarget=manualPitchSmooth=1.0f;
        performanceShapeSmooth=0.0f;
        manualDirection=0; performanceFreeSamples=0.0;
        performanceFreePpq=0.0;
        lastEffectiveSpeed=1.0f;
        currentTapeSpeedGain=1.0f;
        manualTraceActive=false;
        motionState = MotionState::fullSpeed;
        currentSpeed = 1.0f;
        previousEngage = false;

        retriggerRequested.store(MotionDirection::inactive, std::memory_order_relaxed);

        sequencerGateActive.store(false, std::memory_order_relaxed);
        currentSequencerStep.store(-1, std::memory_order_relaxed);
        visualPosition.store(0.0f, std::memory_order_relaxed);
        manualVisualPosition.store(0.0f, std::memory_order_relaxed);
        motionDirection.store(MotionDirection::inactive, std::memory_order_relaxed);
        currentEnvelopeFilterAmount = 0.0f;
        currentEnvelopeVolumeGain = 1.0f;
        currentMuteGain = isFullSpeedMuteEnabled() ? 0.0f : 1.0f;
        currentFluxVariation = targetFluxVariation = 0.0f;
        fluxTargetSamplesRemaining = 0;
        freeSequencerSamplePosition = 0.0;
        previousHostPlaying = false;
        resetWaveformTrace(1.0f, 0.0f);
    }
    const auto channels = juce::jmin(buffer.getNumChannels(), static_cast<int>(tapeBuffer.size()));
    for (int sample = start; sample < start + count; ++sample)
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            const float value = buffer.getSample(ch, sample);
            tapeBuffer[static_cast<size_t>(ch)][static_cast<size_t>(writePosition)] = value;
            characterBuffer[static_cast<size_t>(ch)][static_cast<size_t>(characterWritePosition)] = value;
            envelopeFilterStates[static_cast<size_t>(ch)].fill(value);
        }
        if (channels>0)
        {
            const auto left=buffer.getSample(0,sample);
            const float right=channels>1?buffer.getSample(1,sample):left;
            performance.record(left,right);
            lastPitchOutput={left,right};
        }
        if(validTapeSamples<tapeBufferSize) ++validTapeSamples;
        writePosition = (writePosition + 1) % tapeBufferSize;
        characterWritePosition = (characterWritePosition + 1) % characterBufferSize;
    }
    readPosition = static_cast<double>(writePosition);
}
