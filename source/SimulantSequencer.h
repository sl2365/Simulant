#pragma once

#include <JuceHeader.h>
#include "SequencerTargetOwnership.h"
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
#include <algorithm>
#include <cmath>

namespace simulantfx::sequencer
{
constexpr int bankCount = 3;
constexpr int stepCount = 32;
// Gate parameters are deliberately shared; all other sequence IDs are bank-local.
inline juce::String bankId(const juce::String& id, int bank)
{
    return bank == 0 || id.startsWith("sequencerGate") ? id : id + "_b" + juce::String(bank + 1);
}
inline int bankForId(const juce::String& id)
{
    return id.endsWith("_b2") ? 1 : id.endsWith("_b3") ? 2 : 0;
}
inline juce::String baseId(const juce::String& id)
{
    return bankForId(id) == 0 ? id : id.dropLastCharacters(3);
}

constexpr int targetSlotCount = 16;
constexpr int rateChoiceCount = 14;

enum class Direction
{
    loop = 0,
    bounce,
    reverse,
    played,
    random,
    once
};

enum class GateStepMode
{
    off = 0,
    shortStep,
    longStep,
    rest
};

enum class Waveform
{
    saw = 0,
    sawDouble,
    sawDown,
    sawDownDouble,
    sine,
    sineDouble,
    triangle,
    triangleDouble,
    pulse25,
    pulse25Double,
    square,
    squareDouble,
    pulse75,
    pulse75Double
};

// Switches and enumerated selectors may use the mirrored magnitude response.
// Automatic detects JUCE bool/choice parameters; explicit overrides support
// float-backed radios and rotary choices without changing any parameter IDs.
enum class TargetResponse { automatic, continuous, mirrored };

struct TargetInfo
{
    const char* parameterId;
    const char* displayName;
    TargetResponse response = TargetResponse::automatic;
};

inline constexpr std::array<TargetInfo, 60 + simulantfx::tape::count + simulantfx::vinyl::count + simulantfx::vhs::count + simulantfx::motion::count + simulantfx::wear::count + simulantfx::noise::count + simulantfx::digital::count + simulantfx::tone::count + simulantfx::dynamics::count + simulantfx::creative::count + simulantfx::space::count + simulantfx::echo::count> targets
{{
    { "mix", "Dry / Wet" },
    { "output", "Output" },
    { "sequencerAttack", "Seq Attack" },
    { "sequencerRelease", "Seq Release" },
    { "sequencerPeak", "Seq Depth" },
    { "sequencerMove", "Seq Offset" },
    { "sequencerStart", "Seq Start" },
    { "sequencerEnd", "Seq End" },
    { "sequencerGateShortLength", "Gate Short" },
    { "sequencerGateLongLength", "Gate Long" },
    { "transport_muteAt", "Transport Mute At" },
    { "transport_filterAmount", "Transport Filter" },
    { "transport_volumeAmount", "Transport Volume" },
    { "transport_drive", "Transport Drive" },
    { "transport_wow", "Transport Wow" },
    { "transport_flutter", "Transport Flutter" },
    { "transport_flux", "Transport Flux" },
    { "transport_mix", "Transport Mix" },
    { simulantfx::tape::parameters[simulantfx::tape::formula].id, "Tape Formula" },
    { simulantfx::tape::parameters[simulantfx::tape::speed].id, "Tape Speed" },
    { simulantfx::tape::parameters[simulantfx::tape::drive].id, "Tape Drive" },
    { simulantfx::tape::parameters[simulantfx::tape::bias].id, "Tape Bias" },
    { simulantfx::tape::parameters[simulantfx::tape::hysteresis].id, "Tape Hysteresis" },
    { simulantfx::tape::parameters[simulantfx::tape::bump].id, "Tape Head Bump" },
    { simulantfx::tape::parameters[simulantfx::tape::gap].id, "Tape Head Gap" },
    { simulantfx::tape::parameters[simulantfx::tape::azimuth].id, "Tape Azimuth" },
    { simulantfx::tape::parameters[simulantfx::tape::crosstalk].id, "Tape Crosstalk" },
    { simulantfx::tape::parameters[simulantfx::tape::recordEq].id, "Tape Record EQ" },
    { simulantfx::tape::parameters[simulantfx::tape::playbackEq].id, "Tape Playback EQ" },
    { simulantfx::tape::parameters[simulantfx::tape::noiseReduction].id, "Tape Noise Reduction" },
    { simulantfx::tape::parameters[simulantfx::tape::output].id, "Tape Gain" },
    { simulantfx::tape::parameters[simulantfx::tape::blend].id, "Tape Blend" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::rpm].id, "Vinyl RPM", TargetResponse::mirrored },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::drive].id, "Vinyl Drive" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::stylus].id, "Vinyl Stylus" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::groove].id, "Vinyl Groove" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::warp].id, "Vinyl Warp" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::dust].id, "Vinyl Dust" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::scratch].id, "Vinyl Scratch" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::crackle].id, "Vinyl Crackle" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::rumble].id, "Vinyl Rumble" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::wear].id, "Vinyl Wear" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::skip].id, "Vinyl Skip" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::width].id, "Vinyl Width" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::output].id, "Vinyl Gain" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::blend].id, "Vinyl Blend" },
    { simulantfx::vhs::parameters[simulantfx::vhs::mode].id, "VHS Mode", TargetResponse::mirrored },
    { simulantfx::vhs::parameters[simulantfx::vhs::speed].id, "VHS Speed", TargetResponse::mirrored },
    { simulantfx::vhs::parameters[simulantfx::vhs::drive].id, "VHS Drive" },
    { simulantfx::vhs::parameters[simulantfx::vhs::bandwidth].id, "VHS Bandwidth" },
    { simulantfx::vhs::parameters[simulantfx::vhs::tracking].id, "VHS Tracking" },
    { simulantfx::vhs::parameters[simulantfx::vhs::switching].id, "VHS Head Switching" },
    { simulantfx::vhs::parameters[simulantfx::vhs::jitter].id, "VHS Jitter" },
    { simulantfx::vhs::parameters[simulantfx::vhs::hiss].id, "VHS Hiss" },
    { simulantfx::vhs::parameters[simulantfx::vhs::dropout].id, "VHS Dropout" },
    { simulantfx::vhs::parameters[simulantfx::vhs::compression].id, "VHS Compression" },
    { simulantfx::vhs::parameters[simulantfx::vhs::field].id, "VHS Field Rate", TargetResponse::mirrored },
    { simulantfx::vhs::parameters[simulantfx::vhs::width].id, "VHS Width" },
    { simulantfx::vhs::parameters[simulantfx::vhs::output].id, "VHS Gain" },
    { simulantfx::vhs::parameters[simulantfx::vhs::blend].id, "VHS Blend" },
    { simulantfx::motion::parameters[simulantfx::motion::wow].id, "Motion Wow" },
    { simulantfx::motion::parameters[simulantfx::motion::wowRate].id, "Motion Wow Rate" },
    { simulantfx::motion::parameters[simulantfx::motion::flutter].id, "Motion Flutter" },
    { simulantfx::motion::parameters[simulantfx::motion::flutterRate].id, "Motion Flutter Rate" },
    { simulantfx::motion::parameters[simulantfx::motion::drift].id, "Motion Drift" },
    { simulantfx::motion::parameters[simulantfx::motion::driftRate].id, "Motion Drift Rate" },
    { simulantfx::motion::parameters[simulantfx::motion::flux].id, "Motion Flux" },
    { simulantfx::motion::parameters[simulantfx::motion::fluxRate].id, "Motion Flux Rate" },
    { simulantfx::motion::parameters[simulantfx::motion::stereo].id, "Motion Stereo" },
    { simulantfx::motion::parameters[simulantfx::motion::shape].id, "Motion Shape" },
    { simulantfx::motion::parameters[simulantfx::motion::chorus].id, "Motion Chorus" },
    { simulantfx::motion::parameters[simulantfx::motion::chorusRate].id, "Motion Chorus Rate" },
    { simulantfx::motion::parameters[simulantfx::motion::output].id, "Motion Gain" },
    { simulantfx::motion::parameters[simulantfx::motion::blend].id, "Motion Blend" },
    { simulantfx::wear::parameters[simulantfx::wear::rate].id, "Wear Dropout Rate" },
    { simulantfx::wear::parameters[simulantfx::wear::depth].id, "Wear Dropout Depth" },
    { simulantfx::wear::parameters[simulantfx::wear::length].id, "Wear Dropout Length" },
    { simulantfx::wear::parameters[simulantfx::wear::recovery].id, "Wear Recovery" },
    { simulantfx::wear::parameters[simulantfx::wear::oxide].id, "Wear Oxide Loss" },
    { simulantfx::wear::parameters[simulantfx::wear::age].id, "Wear Age" },
    { simulantfx::wear::parameters[simulantfx::wear::damage].id, "Wear Damage" },
    { simulantfx::wear::parameters[simulantfx::wear::sensitivity].id, "Wear Sensitivity" },
    { simulantfx::wear::parameters[simulantfx::wear::scrape].id, "Wear Scrape" },
    { simulantfx::wear::parameters[simulantfx::wear::flake].id, "Wear Flake" },
    { simulantfx::wear::parameters[simulantfx::wear::spread].id, "Wear Spread" },
    { simulantfx::wear::parameters[simulantfx::wear::tone].id, "Wear Defect Tone" },
    { simulantfx::wear::parameters[simulantfx::wear::output].id, "Wear Gain" },
    { simulantfx::wear::parameters[simulantfx::wear::blend].id, "Wear Blend" },
    { simulantfx::noise::parameters[simulantfx::noise::hiss].id, "Noise Hiss" },
    { simulantfx::noise::parameters[simulantfx::noise::hum].id, "Noise Hum" },
    { simulantfx::noise::parameters[simulantfx::noise::frequency].id, "Noise Hum Frequency" },
    { simulantfx::noise::parameters[simulantfx::noise::buzz].id, "Noise Buzz" },
    { simulantfx::noise::parameters[simulantfx::noise::staticAmount].id, "Noise Static" },
    { simulantfx::noise::parameters[simulantfx::noise::crackle].id, "Noise Crackle" },
    { simulantfx::noise::parameters[simulantfx::noise::rumble].id, "Noise Rumble" },
    { simulantfx::noise::parameters[simulantfx::noise::tone].id, "Noise Noise Tone" },
    { simulantfx::noise::parameters[simulantfx::noise::follow].id, "Noise Follow" },
    { simulantfx::noise::parameters[simulantfx::noise::attack].id, "Noise Follow Attack" },
    { simulantfx::noise::parameters[simulantfx::noise::release].id, "Noise Follow Release" },
    { simulantfx::noise::parameters[simulantfx::noise::width].id, "Noise Noise Width" },
    { simulantfx::noise::parameters[simulantfx::noise::output].id, "Noise Gain" },
    { simulantfx::noise::parameters[simulantfx::noise::blend].id, "Noise Blend" },
    { simulantfx::digital::parameters[simulantfx::digital::bits].id, "Digital Bit Depth" },
    { simulantfx::digital::parameters[simulantfx::digital::rate].id, "Digital Sample Rate" },
    { simulantfx::digital::parameters[simulantfx::digital::dither].id, "Digital Dither" },
    { simulantfx::digital::parameters[simulantfx::digital::jitter].id, "Digital Clock Jitter" },
    { simulantfx::digital::parameters[simulantfx::digital::alias].id, "Digital Aliasing" },
    { simulantfx::digital::parameters[simulantfx::digital::hold].id, "Digital Hold" },
    { simulantfx::digital::parameters[simulantfx::digital::drive].id, "Digital Input Drive" },
    { simulantfx::digital::parameters[simulantfx::digital::bias].id, "Digital Quantiser Bias" },
    { simulantfx::digital::parameters[simulantfx::digital::error].id, "Digital Bit Errors" },
    { simulantfx::digital::parameters[simulantfx::digital::glitch].id, "Digital Glitch" },
    { simulantfx::digital::parameters[simulantfx::digital::tone].id, "Digital Reconstruction Tone" },
    { simulantfx::digital::parameters[simulantfx::digital::spread].id, "Digital Clock Spread" },
    { simulantfx::digital::parameters[simulantfx::digital::output].id, "Digital Gain" },
    { simulantfx::digital::parameters[simulantfx::digital::blend].id, "Digital Blend" },
    { simulantfx::tone::parameters[simulantfx::tone::lowcut].id, "Tone Low Cut" },
    { simulantfx::tone::parameters[simulantfx::tone::highcut].id, "Tone High Cut" },
    { simulantfx::tone::parameters[simulantfx::tone::bassfreq].id, "Tone Bass Frequency" },
    { simulantfx::tone::parameters[simulantfx::tone::bass].id, "Tone Bass Gain" },
    { simulantfx::tone::parameters[simulantfx::tone::midfreq].id, "Tone Mid Frequency" },
    { simulantfx::tone::parameters[simulantfx::tone::mid].id, "Tone Mid Gain" },
    { simulantfx::tone::parameters[simulantfx::tone::midwidth].id, "Tone Mid Width" },
    { simulantfx::tone::parameters[simulantfx::tone::treblefreq].id, "Tone Treble Frequency" },
    { simulantfx::tone::parameters[simulantfx::tone::treble].id, "Tone Treble Gain" },
    { simulantfx::tone::parameters[simulantfx::tone::presence].id, "Tone Presence" },
    { simulantfx::tone::parameters[simulantfx::tone::drive].id, "Tone Speaker Drive" },
    { simulantfx::tone::parameters[simulantfx::tone::width].id, "Tone Stereo Width" },
    { simulantfx::tone::parameters[simulantfx::tone::output].id, "Tone Gain" },
    { simulantfx::tone::parameters[simulantfx::tone::blend].id, "Tone Blend" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::threshold].id, "Dynamics Threshold" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::ratio].id, "Dynamics Ratio" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::knee].id, "Dynamics Knee" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::attack].id, "Dynamics Attack" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::release].id, "Dynamics Release" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::detector].id, "Dynamics Detector" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::scfreq].id, "Dynamics Sidechain Frequency" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::link].id, "Dynamics Stereo Link" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::punch].id, "Dynamics Transient Punch" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::warmth].id, "Dynamics Warmth" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::ceiling].id, "Dynamics Ceiling" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::makeup].id, "Dynamics Makeup Gain" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::output].id, "Dynamics Gain" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::blend].id, "Dynamics Blend" },
    { simulantfx::creative::parameters[simulantfx::creative::mode].id, "Playback Mode" },
    { simulantfx::creative::parameters[simulantfx::creative::speed].id, "Playback Speed" },
    { simulantfx::creative::parameters[simulantfx::creative::length].id, "Playback Length" },
    { simulantfx::creative::parameters[simulantfx::creative::position].id, "Playback Position" },
    { simulantfx::creative::parameters[simulantfx::creative::grain].id, "Playback Grain" },
    { simulantfx::creative::parameters[simulantfx::creative::fade].id, "Playback Fade" },
    { simulantfx::creative::parameters[simulantfx::creative::output].id, "Playback Gain" },
    { simulantfx::creative::parameters[simulantfx::creative::blend].id, "Playback Blend" },
    { simulantfx::space::parameters[simulantfx::space::predelay].id, "Space Predelay" },
    { simulantfx::space::parameters[simulantfx::space::size].id, "Space Size" },
    { simulantfx::space::parameters[simulantfx::space::decay].id, "Space Decay" },
    { simulantfx::space::parameters[simulantfx::space::diffusion].id, "Space Diffusion" },
    { simulantfx::space::parameters[simulantfx::space::damp].id, "Space Damping" },
    { simulantfx::space::parameters[simulantfx::space::lowcut].id, "Space Low Cut" },
    { simulantfx::space::parameters[simulantfx::space::highcut].id, "Space High Cut" },
    { simulantfx::space::parameters[simulantfx::space::modulation].id, "Space Modulation" },
    { simulantfx::space::parameters[simulantfx::space::rate].id, "Space Modulation Rate" },
    { simulantfx::space::parameters[simulantfx::space::spring].id, "Space Spring" },
    { simulantfx::space::parameters[simulantfx::space::grain].id, "Space Grain" },
    { simulantfx::space::parameters[simulantfx::space::width].id, "Space Width" },
    { simulantfx::space::parameters[simulantfx::space::output].id, "Space Gain" },
    { simulantfx::space::parameters[simulantfx::space::blend].id, "Space Blend" },
    { simulantfx::echo::parameters[simulantfx::echo::time].id, "Echo Time" },
    { simulantfx::echo::parameters[simulantfx::echo::heads].id, "Echo Heads", TargetResponse::mirrored },
    { simulantfx::echo::parameters[simulantfx::echo::spacing].id, "Echo Head Spacing" },
    { simulantfx::echo::parameters[simulantfx::echo::feedback].id, "Echo Feedback" },
    { simulantfx::echo::parameters[simulantfx::echo::drive].id, "Echo Drive" },
    { simulantfx::echo::parameters[simulantfx::echo::wow].id, "Echo Wow" },
    { simulantfx::echo::parameters[simulantfx::echo::flutter].id, "Echo Flutter" },
    { simulantfx::echo::parameters[simulantfx::echo::age].id, "Echo Age" },
    { simulantfx::echo::parameters[simulantfx::echo::lowcut].id, "Echo Low Cut" },
    { simulantfx::echo::parameters[simulantfx::echo::highcut].id, "Echo High Cut" },
    { simulantfx::echo::parameters[simulantfx::echo::cross].id, "Echo Cross Feedback" },
    { simulantfx::echo::parameters[simulantfx::echo::width].id, "Echo Width" },
    { simulantfx::echo::parameters[simulantfx::echo::output].id, "Echo Gain" },
    { simulantfx::echo::parameters[simulantfx::echo::blend].id, "Echo Blend" },
    { simulantfx::tape::parameters[simulantfx::tape::machine].id, "Tape Machine" },
    { simulantfx::tape::parameters[simulantfx::tape::calibration].id, "Tape Calibration" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::pressing].id, "Vinyl Record" },
    { simulantfx::vinyl::parameters[simulantfx::vinyl::cartridge].id, "Vinyl Cartridge" },
    { simulantfx::vhs::parameters[simulantfx::vhs::format].id, "VHS Format" },
    { simulantfx::vhs::parameters[simulantfx::vhs::deck].id, "VHS Deck" },
    { simulantfx::motion::parameters[simulantfx::motion::profile].id, "Motion Profile" },
    { simulantfx::motion::parameters[simulantfx::motion::scrapeFlutter].id, "Motion Scrape Flutter" },
    { simulantfx::wear::parameters[simulantfx::wear::profile].id, "Wear Profile" },
    { simulantfx::wear::parameters[simulantfx::wear::cluster].id, "Wear Cluster" },
    { simulantfx::noise::parameters[simulantfx::noise::profile].id, "Noise Profile" },
    { simulantfx::noise::parameters[simulantfx::noise::interference].id, "Noise Interference" },
    { simulantfx::digital::parameters[simulantfx::digital::profile].id, "Digital Profile" },
    { simulantfx::digital::parameters[simulantfx::digital::compand].id, "Digital Companding" },
    { simulantfx::tone::parameters[simulantfx::tone::profile].id, "Tone Profile" },
    { simulantfx::tone::parameters[simulantfx::tone::tilt].id, "Tone Tilt" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::profile].id, "Dynamics Profile" },
    { simulantfx::dynamics::parameters[simulantfx::dynamics::adapt].id, "Dynamics Adaptive Release" },
    { simulantfx::space::parameters[simulantfx::space::profile].id, "Space Profile" },
    { simulantfx::space::parameters[simulantfx::space::early].id, "Space Early Reflections" },
    { simulantfx::echo::parameters[simulantfx::echo::profile].id, "Echo Profile" },
    { simulantfx::echo::parameters[simulantfx::echo::smear].id, "Echo Smear" },
    { simulantfx::creative::parameters[simulantfx::creative::timing].id, "Playback Sync", TargetResponse::mirrored },
    { simulantfx::creative::parameters[simulantfx::creative::division].id, "Playback Division" },
    { simulantfx::creative::parameters[simulantfx::creative::pitch].id, "Playback Pitch" },
    { simulantfx::echo::parameters[simulantfx::echo::sync].id, "Echo Sync", TargetResponse::mirrored },
    { simulantfx::echo::parameters[simulantfx::echo::division].id, "Echo Division" },
    { "transport_pitchAmount", "Transport Speed Amount" },
    { simulantfx::creative::parameters[simulantfx::creative::quantise].id, "Playback Quantise" },
    { simulantfx::creative::parameters[simulantfx::creative::direction].id, "Playback Direction", TargetResponse::mirrored },
    { simulantfx::creative::parameters[simulantfx::creative::scatter].id, "Playback Scatter" },
    { simulantfx::creative::parameters[simulantfx::creative::spread].id, "Playback Spread" },
    { "sequencerAttack_b2", "S2 Att" },
    { "sequencerRelease_b2", "S2 Rel" },
    { "sequencerPeak_b2", "S2 Depth" },
    { "sequencerMove_b2", "S2 Offset" },
    { "sequencerStart_b2", "S2 Start" },
    { "sequencerEnd_b2", "S2 End" },
    { "sequencerAttack_b3", "S3 Att" },
    { "sequencerRelease_b3", "S3 Rel" },
    { "sequencerPeak_b3", "S3 Depth" },
    { "sequencerMove_b3", "S3 Offset" },
    { "sequencerStart_b3", "S3 Start" },
    { "sequencerEnd_b3", "S3 End" },
    { "sequencerGateAttack", "Gate Att" },
    { "sequencerGateRelease", "Gate Rel" },
    { "transport_manualSpeed", "TapeStop Position" },
    { "transport_performanceShape", "TapeStop Shape" },
    { "transport_slice", "TapeStop Slice Division", TargetResponse::continuous },
    { "transport_sliceMs", "TapeStop Slice Time" },
    { "transport_loopHold", "TapeStop Freeze", TargetResponse::mirrored },
    { "bypass", "Bypass" },
    { "tapeEnabled", "Tape Power" },
    { "vinylEnabled", "Vinyl Power" },
    { "vhsEnabled", "VHS Power" },
    { "motionEnabled", "Motion Power" },
    { "wearEnabled", "Wear Power" },
    { "noiseEnabled", "Noise Power" },
    { "digitalEnabled", "Digital Power" },
    { "toneEnabled", "Tone Power" },
    { "dynamicsEnabled", "Dynamics Power" },
    { "spaceEnabled", "Space Power" },
    { "echoEnabled", "Echo Power" },
    { "creativeEnabled", "Playback Power" },
    { "transportEnabled", "TapeStop Power" },
    { "envSensitivity", "ENV Sens" },
    { "envAttack", "ENV Attack" },
    { "envRelease", "ENV Release" },
    { "envHP", "ENV HP" },
    { "envLP", "ENV LP" },
    { "envDepth", "ENV Depth" },
    { "envEnabled", "ENV Power" },
    { "envExternal", "ENV Source" }
}};

inline constexpr int tapeFirstTargetChoice = 19;
inline constexpr int vinylFirstTargetChoice = tapeFirstTargetChoice + static_cast<int>(simulantfx::tape::machine);
inline constexpr int vhsFirstTargetChoice = vinylFirstTargetChoice + static_cast<int>(simulantfx::vinyl::pressing);
inline constexpr int motionFirstTargetChoice = vhsFirstTargetChoice + static_cast<int>(simulantfx::vhs::format);
inline constexpr int wearFirstTargetChoice = motionFirstTargetChoice + static_cast<int>(simulantfx::motion::profile);
inline constexpr int noiseFirstTargetChoice = wearFirstTargetChoice + static_cast<int>(simulantfx::wear::profile);
inline constexpr int digitalFirstTargetChoice = noiseFirstTargetChoice + static_cast<int>(simulantfx::noise::profile);
inline constexpr int toneFirstTargetChoice = digitalFirstTargetChoice + static_cast<int>(simulantfx::digital::profile);
inline constexpr int dynamicsFirstTargetChoice = toneFirstTargetChoice + static_cast<int>(simulantfx::tone::profile);
inline constexpr int creativeFirstTargetChoice = dynamicsFirstTargetChoice + static_cast<int>(simulantfx::dynamics::profile);
inline constexpr int spaceFirstTargetChoice = creativeFirstTargetChoice + static_cast<int>(simulantfx::creative::timing);
inline constexpr int echoFirstTargetChoice = spaceFirstTargetChoice + static_cast<int>(simulantfx::space::profile);
inline constexpr int tapeAdvancedFirstTargetChoice = echoFirstTargetChoice + static_cast<int>(simulantfx::echo::profile);
inline constexpr int tapeTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::tape::machine ? tapeFirstTargetChoice + static_cast<int>(i)
        : tapeAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::tape::machine);
}
static_assert(tapeAdvancedFirstTargetChoice == 181);
static_assert(tapeTargetChoice(simulantfx::tape::calibration) == 182);
inline constexpr int vinylAdvancedFirstTargetChoice = tapeTargetChoice(simulantfx::tape::calibration) + 1;
inline constexpr int vinylTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::vinyl::pressing ? vinylFirstTargetChoice + static_cast<int>(i)
        : vinylAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::vinyl::pressing);
}
static_assert(vinylAdvancedFirstTargetChoice == 183);
static_assert(vinylTargetChoice(simulantfx::vinyl::cartridge) == 184);
inline constexpr int vhsAdvancedFirstTargetChoice = vinylTargetChoice(simulantfx::vinyl::cartridge) + 1;
inline constexpr int vhsTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::vhs::format ? vhsFirstTargetChoice + static_cast<int>(i)
        : vhsAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::vhs::format);
}
static_assert(vhsAdvancedFirstTargetChoice == 185);
static_assert(vhsTargetChoice(simulantfx::vhs::deck) == 186);
inline constexpr int motionAdvancedFirstTargetChoice = vhsTargetChoice(simulantfx::vhs::deck) + 1;
inline constexpr int motionTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::motion::profile ? motionFirstTargetChoice + static_cast<int>(i)
        : motionAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::motion::profile);
}
static_assert(motionAdvancedFirstTargetChoice == 187);
static_assert(motionTargetChoice(simulantfx::motion::scrapeFlutter) == 188);
inline constexpr int wearAdvancedFirstTargetChoice = motionTargetChoice(simulantfx::motion::scrapeFlutter) + 1;
inline constexpr int wearTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::wear::profile ? wearFirstTargetChoice + static_cast<int>(i)
        : wearAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::wear::profile);
}
static_assert(wearAdvancedFirstTargetChoice == 189);
static_assert(wearTargetChoice(simulantfx::wear::cluster) == 190);
inline constexpr int noiseAdvancedFirstTargetChoice = wearTargetChoice(simulantfx::wear::cluster) + 1;
inline constexpr int noiseTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::noise::profile ? noiseFirstTargetChoice + static_cast<int>(i)
        : noiseAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::noise::profile);
}
static_assert(noiseAdvancedFirstTargetChoice == 191);
static_assert(noiseTargetChoice(simulantfx::noise::interference) == 192);
inline constexpr int digitalAdvancedFirstTargetChoice = noiseTargetChoice(simulantfx::noise::interference) + 1;
inline constexpr int digitalTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::digital::profile ? digitalFirstTargetChoice + static_cast<int>(i)
        : digitalAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::digital::profile);
}
static_assert(digitalAdvancedFirstTargetChoice == 193);
static_assert(digitalTargetChoice(simulantfx::digital::compand) == 194);
inline constexpr int toneAdvancedFirstTargetChoice = digitalTargetChoice(simulantfx::digital::compand) + 1;
inline constexpr int toneTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::tone::profile ? toneFirstTargetChoice + static_cast<int>(i)
        : toneAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::tone::profile);
}
static_assert(toneAdvancedFirstTargetChoice == 195);
static_assert(toneTargetChoice(simulantfx::tone::tilt) == 196);
inline constexpr int dynamicsAdvancedFirstTargetChoice = toneTargetChoice(simulantfx::tone::tilt) + 1;
inline constexpr int dynamicsTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::dynamics::profile ? dynamicsFirstTargetChoice + static_cast<int>(i)
        : dynamicsAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::dynamics::profile);
}
static_assert(dynamicsAdvancedFirstTargetChoice == 197);
static_assert(dynamicsTargetChoice(simulantfx::dynamics::adapt) == 198);
inline constexpr int spaceAdvancedFirstTargetChoice = dynamicsTargetChoice(simulantfx::dynamics::adapt) + 1;
inline constexpr int spaceTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::space::profile ? spaceFirstTargetChoice + static_cast<int>(i)
        : spaceAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::space::profile);
}
static_assert(spaceAdvancedFirstTargetChoice == 199);
static_assert(spaceTargetChoice(simulantfx::space::early) == 200);
inline constexpr int echoAdvancedFirstTargetChoice = spaceTargetChoice(simulantfx::space::early) + 1;
inline constexpr int echoTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::echo::profile ? echoFirstTargetChoice + static_cast<int>(i)
        : i < simulantfx::echo::sync ? echoAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::echo::profile)
        : 206 + static_cast<int>(i - simulantfx::echo::sync);
}
static_assert(echoAdvancedFirstTargetChoice == 201);
static_assert(echoTargetChoice(simulantfx::echo::smear) == 202);
inline constexpr int creativeAdvancedFirstTargetChoice = echoTargetChoice(simulantfx::echo::smear) + 1;
inline constexpr int creativeTargetChoice(std::size_t i) noexcept
{
    return i < simulantfx::creative::timing ? creativeFirstTargetChoice + static_cast<int>(i)
        : i < simulantfx::creative::quantise ? creativeAdvancedFirstTargetChoice + static_cast<int>(i - simulantfx::creative::timing)
        : 209 + static_cast<int>(i - simulantfx::creative::quantise);
}
static_assert(creativeAdvancedFirstTargetChoice == 203);
static_assert(creativeTargetChoice(simulantfx::creative::pitch) == 205);
static_assert(echoTargetChoice(simulantfx::echo::sync) == 206);
static_assert(echoTargetChoice(simulantfx::echo::division) == 207);
inline constexpr int transportPitchAmountTargetChoice = 208;
static_assert(creativeTargetChoice(simulantfx::creative::quantise) == 209);
inline constexpr int legacyTargetCount = creativeTargetChoice(simulantfx::creative::spread);
static_assert(legacyTargetCount == 212);
inline constexpr int previousTargetCount = legacyTargetCount + 19;
inline constexpr int bypassTargetChoice = previousTargetCount + 1;
inline constexpr int modulePowerTargetChoice(std::size_t i) noexcept { return bypassTargetChoice + 1 + static_cast<int>(i); }
inline constexpr int envSensitivityTargetChoice = bypassTargetChoice + 14;
inline constexpr int envAttackTargetChoice = envSensitivityTargetChoice + 1;
inline constexpr int envReleaseTargetChoice = envSensitivityTargetChoice + 2;
inline constexpr int envHPTargetChoice = envSensitivityTargetChoice + 3;
inline constexpr int envLPTargetChoice = envSensitivityTargetChoice + 4;
inline constexpr int envDepthTargetChoice = envSensitivityTargetChoice + 5;
inline constexpr int envEnabledTargetChoice = envSensitivityTargetChoice + 6;
inline constexpr int envExternalTargetChoice = envSensitivityTargetChoice + 7;
static_assert(envExternalTargetChoice == static_cast<int>(targets.size()));
inline constexpr int envBank = 3;
inline constexpr bool isEnvelopeDestination(int choice) noexcept
{
    return choice == 1 || choice == 2 || (choice >= 11 && choice <= legacyTargetCount)
        || (choice >= legacyTargetCount + 15 && choice < envSensitivityTargetChoice);
}
inline constexpr int canonicalTargetChoice(int choice) noexcept { return choice; }
inline juce::String envTargetId(int slot) { return "envTarget" + juce::String(slot + 1); }
inline juce::String envTargetDepthId(int slot) { return envTargetId(slot) + "_depth"; }
inline juce::String envTargetEnabledId(int slot) { return envTargetId(slot) + "_enabled"; }


inline constexpr int transportTargetChoice(int index) noexcept
{
    return index < 8 ? 11 + index : index == 8 ? transportPitchAmountTargetChoice : legacyTargetCount + 6 + index;
}
inline constexpr int mixTargetChoice = 1;
inline constexpr int outputTargetChoice = 2;
inline constexpr int sequencerAttackTargetChoice = 3;
inline constexpr int sequencerReleaseTargetChoice = 4;
inline constexpr int sequencerDepthTargetChoice = 5;
inline constexpr int sequencerOffsetTargetChoice = 6;
inline constexpr int sequencerStartTargetChoice = 7;
inline constexpr int sequencerEndTargetChoice = 8;
inline constexpr int sequencerGateShortTargetChoice = 9;
inline constexpr int sequencerGateLongTargetChoice = 10;

inline constexpr int sequencerGateAttackTargetChoice = legacyTargetCount + 13;
inline constexpr int sequencerGateReleaseTargetChoice = legacyTargetCount + 14;

inline constexpr int bankControlChoice(int baseChoice, int bank) noexcept
{
    return bank == 0 ? baseChoice : legacyTargetCount + 1 + (bank - 1) * 6 + baseChoice - sequencerAttackTargetChoice;
}

inline int targetChoiceForParameter(const juce::String& parameterId)
{
    for (size_t index = 0; index < targets.size(); ++index)
        if (parameterId == targets[index].parameterId)
            return static_cast<int>(index) + 1;
    return 0;
}

inline juce::String targetName(int choice)
{
    if (choice <= 0 || choice > static_cast<int>(targets.size()))
        return {};
    return targets[static_cast<size_t>(choice - 1)].displayName;
}

inline juce::String stepParameterId(int step, int bank = 0)
{
    return bankId("seqStep" + juce::String(step + 1), bank);
}

inline juce::String gateStepParameterId(int step)
{
    return "sequencerGateStep" + juce::String(step + 1);
}

inline GateStepMode gateStepModeFromChoice(float choice) noexcept
{
    return static_cast<GateStepMode>(juce::jlimit(
        static_cast<int>(GateStepMode::off),
        static_cast<int>(GateStepMode::rest),
        static_cast<int>(std::lround(choice))));
}

// Two cascaded one-poles give an S-shaped step response, with a soft start
// and tail. Keep both states across interrupted pulses and routing changes.
inline double gateSmoothingCoefficient(float milliseconds, double sampleRate) noexcept
{
    // Zero is a true hard edge, not a short ramp. Avoid division by zero.
    if (milliseconds <= 0.0f) return 1.0;
    const double seconds = 0.001 * std::clamp(static_cast<double>(milliseconds), 0.0, 100.0);
    return -std::expm1(-1.0 / (seconds * (std::max)(1.0, sampleRate)));
}

class GateEnvelope
{
public:
    void reset() noexcept { stage = gain = 1.0; }
    bool open() const noexcept { return stage == 1.0 && gain == 1.0; }

    float advance(float target, double attack, double release) noexcept
    {
        const double end = static_cast<double>(target);
        if (stage == end && gain == end)
            return target;
        // Bypass both stages on an instantaneous opening/closing edge,
        // even when the previous pulse was interrupted mid-envelope.
        if ((attack >= 1.0 && (end > stage || end > gain))
            || (release >= 1.0 && (end < stage || end < gain)))
        {
            stage = gain = end;
            return target;
        }
        stage += (end - stage) * (end > stage ? attack : release);
        // Choose the second stage's time by its own direction: when the
        // target reverses, it can finish its current motion before turning.
        gain += (stage - gain) * (stage > gain ? attack : release);
        // Snap only below -140 dB of remaining gain error, avoiding tails
        // that never reach exact unity/silence and allowing idle paths to sleep.
        if (std::abs(end - stage) < 1.0e-7 && std::abs(end - gain) < 1.0e-7)
            stage = gain = end;
        return static_cast<float>(gain);
    }
private:
    double stage = 1.0, gain = 1.0;
};

// Independent envelopes at the three existing insertion points. A mode change
// returns the outgoing route to unity using GT ATT (instantaneous at 0 ms).
class GateRouteEnvelopes
{
public:
    void reset() noexcept { for (auto& envelope : routes) envelope.reset(); }
    bool open() const noexcept { return routes[0].open() && routes[1].open() && routes[2].open(); }
    std::array<float, 3> advance(int mode, float target, double attack, double release) noexcept
    {
        std::array<float, 3> gains { 1.0f, 1.0f, 1.0f };
        for (size_t route = 0; route < routes.size(); ++route)
        {
            const bool selected = mode == static_cast<int>(route);
            if (selected || !routes[route].open())
                gains[route] = routes[route].advance(selected ? target : 1.0f, attack, release);
        }
        return gains;
    }
private:
    std::array<GateEnvelope, 3> routes {};
};

inline float gateStepTarget(GateStepMode mode, float position,
                            float shortLength, float longLength) noexcept
{
    position = juce::jlimit(0.0f, 1.0f, position);
    shortLength = juce::jlimit(0.10f, 0.60f, shortLength);
    longLength = juce::jlimit(0.65f, 0.95f, longLength);

    switch (mode)
    {
        case GateStepMode::shortStep:
            return position < shortLength ? 1.0f : 0.0f;
        case GateStepMode::longStep:
            return position < longLength ? 1.0f : 0.0f;
        case GateStepMode::rest:
            return 1.0f;
        case GateStepMode::off:
        default:
            return 0.0f;
    }
}

inline juce::String targetParameterId(int slot, int bank = 0)
{
    return bankId("seqTarget" + juce::String(slot + 1), bank);
}

using TargetLayout = dca::targetOwnership::Layout<bankCount, targetSlotCount, targets.size()>;

inline bool isTargetAssignmentId(const juce::String& id)
{
    const auto base = baseId(id);
    if (base.startsWith("envTarget"))
    {
        const auto envNumber = base.substring(9);
        return envNumber.isNotEmpty() && envNumber.containsOnly("0123456789");
    }
    if (!base.startsWith("seqTarget")) return false;
    const auto number = base.substring(9);
    return number.isNotEmpty() && number.containsOnly("0123456789");
}

inline juce::String targetEnabledParameterId(int slot, int bank = 0)
{
    return bankId("seqTargetEnabled" + juce::String(slot + 1), bank);
}

inline juce::String targetDepthParameterId(int slot, int bank = 0)
{
    return bankId(targetParameterId(slot) + "_depth", bank);
}

inline juce::String targetPhaseParameterId(int slot, int bank = 0)
{
    return bankId(targetParameterId(slot) + "_phase", bank);
}

inline double phaseWithTargetOffset(double phase, int length, Direction direction,
                                    float phaseFraction) noexcept
{
    // A full turn is identical to zero. ONCE never wraps or retriggers.
    phaseFraction = juce::jlimit(0.0f, 1.0f, phaseFraction);
    if (phaseFraction <= 0.0f || phaseFraction >= 1.0f)
        return phase;
    length = juce::jmax(1, length);
    const int cycleLength = direction == Direction::bounce && length > 1
                          ? 2 * (length - 1)
                          : direction == Direction::random ? length * 8 : length;
    return phase + static_cast<double>(phaseFraction) * cycleLength;
}

inline float applyTargetDepth(float canonicalSequenceValue, bool,
                              float depth) noexcept
{
    // Both sequence displays share one canonical domain: 0.5 is
    // neutral, Unipolar uses 0.5-1.0 and Bipolar uses 0.0-1.0. Moving towards
    // that neutral point makes 0% hold the saved destination and 100% retain
    // the established modulation exactly.
    canonicalSequenceValue = juce::jlimit(
        0.0f, 1.0f, canonicalSequenceValue);
    depth = juce::jlimit(0.0f, 1.0f, depth);
    return 0.5f + (canonicalSequenceValue - 0.5f) * depth;
}

// Only the owning bank/slot may publish modulation for a destination.
struct ModulationSample
{
    float canonical = 0.5f, depth = 0.0f;
    bool assigned = false, bipolar = false, negative = false;
};
using ModulationFrame = std::array<ModulationSample, targets.size() + 1>;

// The owning active target requests hard steps only at nonzero target depth,
// with no sequencer attack/release, or when the Step mode holds exact steps.
inline bool hardStepModulation(const ModulationSample& sample, bool stepMode,
                               float attack, float release) noexcept
{
    return sample.assigned && sample.depth > 0.0f
        && (stepMode || (attack <= 0.000001f && release <= 0.000001f));
}

// Keep the normal automation ramp for every other destination. Use this on
// generic parameter ramps, not product-specific engine/transport transitions.
template <typename Smoother, typename Value>
inline void setModulatedTarget(Smoother& smoother, Value value, bool immediate) noexcept
{
    if (immediate) smoother.setCurrentAndTargetValue(value);
    else smoother.setTargetValue(value);
}
inline float modulatedNormalised(float base, const ModulationSample& sample) noexcept
{
    const float canonical = applyTargetDepth(sample.canonical, sample.bipolar, sample.depth);
    if (sample.bipolar)
        return base + (2.0f * canonical - 1.0f) * juce::jmin(base, 1.0f - base);
    const float amount = juce::jlimit(0.0f, 1.0f, 2.0f * canonical - 1.0f);
    return sample.negative ? base - amount * base : base + amount * (1.0f - base);
}
// Both unipolar polarities store magnitude in canonical [0.5, 1].
// Bipolar stores signed values in [0, 1]. Select a discrete state from
// the shaped step FIRST, then apply the individual target depth to that
// state, never to the raw step magnitude before its threshold.
inline float mirroredSelectorNormalised(float base, const ModulationSample& sample,
                                        int choiceCount) noexcept
{
    if (choiceCount < 2) return base;
    const float signedValue=2.0f*juce::jlimit(0.0f,1.0f,sample.canonical)-1.0f;
    const float magnitude=sample.bipolar?std::abs(signedValue):juce::jlimit(0.0f,1.0f,signedValue);
    const float depth=juce::jlimit(0.0f,1.0f,sample.depth);
    if (depth <= 0.0f) return base;
    // A binary switch has no partial state. Below half depth retain the
    // saved state; at half depth or greater use the visible +/-50% crossing.
    if (choiceCount == 2)
        return depth >= 0.5f ? (magnitude >= 0.5f ? 1.0f : 0.0f) : base;
    const float intervals=static_cast<float>(choiceCount-1);
    const float selected=std::round(magnitude*intervals)/intervals;
    // For a radio group, depth limits movement from its saved choice toward
    // the already selected option; snap the result to a legal choice.
    return std::round((base+(selected-base)*depth)*intervals)/intervals;
}
inline float combineModulation(float base, const std::array<ModulationFrame, bankCount>& frames,
                               int target, int selectorChoiceCount = 0) noexcept
{
    for (const auto& frame : frames)
    {
        const auto& sample = frame[static_cast<size_t>(target)];
        if (sample.assigned)
            return juce::jlimit(0.0f, 1.0f, selectorChoiceCount > 0
                ? mirroredSelectorNormalised(base, sample, selectorChoiceCount) : modulatedNormalised(base, sample));
    }
    return juce::jlimit(0.0f, 1.0f, base);
}
// The visible Power LED is the opposite of the stored Bypass parameter.
// Evaluate the shared switch threshold in Power space, then return Bypass
// space to the existing audio crossfade and animation code.
inline float combineBypassAsPower(float baseBypass,
    const std::array<ModulationFrame, bankCount>& frames) noexcept
{
    return 1.0f - combineModulation(1.0f - baseBypass, frames, bypassTargetChoice, 2);
}
inline double beatsForRate(int rateIndex) noexcept
{
    constexpr std::array<double, rateChoiceCount> beats
    {
        1.0 / 32.0, 1.0 / 24.0, 1.0 / 16.0, 1.0 / 12.0,
        1.0 / 8.0, 1.0 / 6.0, 1.0 / 4.0, 1.0 / 3.0,
        1.0 / 2.0, 2.0 / 3.0, 1.0, 4.0 / 3.0, 2.0, 4.0
    };
    return beats[static_cast<size_t>(juce::jlimit(
        0, rateChoiceCount - 1, rateIndex))];
}

inline unsigned hash(unsigned value) noexcept
{
    value ^= value >> 16;
    value *= 0x7feb352dU;
    value ^= value >> 15;
    value *= 0x846ca68bU;
    value ^= value >> 16;
    return value;
}

inline int greatestCommonDivisor(int left, int right) noexcept
{
    while (right != 0)
    {
        const int remainder = left % right;
        left = right;
        right = remainder;
    }
    return left;
}

inline int randomOffset(int tick, int length) noexcept
{
    if (length <= 1)
        return 0;
    const int shuffle = tick / length;
    const int position = tick % length;
    const unsigned seed = hash(static_cast<unsigned>(length * 131
                                                     + shuffle * 977));
    int stride = 1 + static_cast<int>(seed
        % static_cast<unsigned>(length - 1));
    while (greatestCommonDivisor(stride, length) != 1)
        stride = stride % (length - 1) + 1;
    const int offset = static_cast<int>(
        hash(static_cast<unsigned>(length) ^ 0x9e3779b9U)
        % static_cast<unsigned>(length));
    return (offset + (shuffle & 1) + position * stride) % length;
}

struct Position
{
    int current = 0;
    int previous = 0;
    float fraction = 0.0f;
};

// One-shot playback has a half-open range. Never wrap the gate or modulation.
inline bool oncePhaseActive(double phase, int length) noexcept
{
    return phase >= 0.0 && phase < static_cast<double>(length);
}

inline Position positionForPhase(double phase, int length,
                                 Direction direction) noexcept
{
    length = juce::jmax(1, length);
    if (direction == Direction::once)
    {
        phase = juce::jlimit(0.0, static_cast<double>(length), phase);
        const int tick = juce::jmin(length - 1, static_cast<int>(std::floor(phase)));
        return { tick, juce::jmax(0, tick - 1),
                 static_cast<float>(phase - static_cast<double>(tick)) };
    }
    const int cycleLength = direction == Direction::bounce && length > 1
                          ? 2 * (length - 1)
                          : direction == Direction::random ? length * 8
                          : length;
    phase = std::fmod(phase, static_cast<double>(cycleLength));
    if (phase < 0.0)
        phase += static_cast<double>(cycleLength);
    const int tick = juce::jlimit(
        0, cycleLength - 1, static_cast<int>(std::floor(phase)));
    const auto offsetAt = [=](int value)
    {
        value = (value % cycleLength + cycleLength) % cycleLength;
        if (direction == Direction::reverse)
            return length - 1 - value;
        if (direction == Direction::bounce && value >= length)
            return cycleLength - value;
        if (direction == Direction::random)
            return randomOffset(value, length);
        return value;
    };
    return { offsetAt(tick), offsetAt(tick - 1),
             static_cast<float>(phase - std::floor(phase)) };
}

inline float transition(float previous, float current, float position,
                        float attack, float release) noexcept
{
    previous = juce::jlimit(0.0f, 1.0f, previous);
    current = juce::jlimit(0.0f, 1.0f, current);
    if (std::abs(current - previous) <= 0.0001f)
        return current;
    const float amount = juce::jlimit(
        0.0f, 1.0f, current >= previous ? attack : release);
    if (amount <= 0.000001f)
        return current;
    const float progress = juce::jlimit(0.0f, 1.0f, position / amount);
    const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
    return previous + eased * (current - previous);
}

inline float applyDepthOffset(float value, float minimum, float maximum,
                              float depth, float offsetAmount,
                              bool bipolar) noexcept
{
    value = juce::jlimit(0.0f, 1.0f, value);
    minimum = juce::jlimit(0.0f, 1.0f, minimum);
    maximum = juce::jlimit(minimum, 1.0f, maximum);
    depth = juce::jlimit(-1.0f, 1.0f, depth);
    offsetAmount = juce::jlimit(-1.0f, 1.0f, offsetAmount);
    const float lowerLimit = bipolar ? -1.0f : 0.0f;
    const auto toWorking = [lowerLimit](float input)
    {
        return juce::jlimit(lowerLimit, 1.0f, 2.0f * input - 1.0f);
    };
    const auto fromWorking = [](float input)
    {
        return juce::jlimit(0.0f, 1.0f, 0.5f * (input + 1.0f));
    };
    float workingValue = toWorking(value);
    float workingMinimum = toWorking(minimum);
    float workingMaximum = toWorking(maximum);
    if (depth <= 0.0f)
    {
        // Preserve the original contraction and neutral arithmetic exactly.
        const float scale = 1.0f + depth;
        workingValue *= scale;
        workingMinimum *= scale;
        workingMaximum *= scale;
    }
    else
    {
        // Positive DEPTH is the inverse of contraction: every step travels
        // linearly toward its full-scale endpoint, including silent steps.
        // Both unipolar modes share a positive magnitude; the negative mode's
        // sign is applied later. Bipolar retains the original sign (zero ties
        // go toward positive full scale). The original steps are never edited.
        const auto expand = [depth, bipolar](float input)
        {
            const float endpoint = bipolar && input < 0.0f ? -1.0f : 1.0f;
            return input * (1.0f - depth) + endpoint * depth;
        };
        workingValue = expand(workingValue);
        workingMinimum = expand(workingMinimum);
        workingMaximum = expand(workingMaximum);
    }
    const float offset = offsetAmount >= 0.0f
        ? offsetAmount * (1.0f - workingMaximum)
        : (-offsetAmount) * (lowerLimit - workingMinimum);
    return fromWorking(workingValue + offset);
}

inline float evaluate(
    const std::array<float, stepCount>& steps,
    double phase, int firstStep, int lastStep, Direction direction,
    float attack, float release, int* activeStep = nullptr) noexcept
{
    firstStep = juce::jlimit(0, stepCount - 1, firstStep);
    lastStep = juce::jlimit(firstStep, stepCount - 1, lastStep);
    const auto position = positionForPhase(
        phase, lastStep - firstStep + 1, direction);
    const int currentStep = firstStep + position.current;
    const int previousStep = firstStep + position.previous;
    if (activeStep != nullptr)
        *activeStep = currentStep;
    return transition(steps[static_cast<size_t>(previousStep)],
                      steps[static_cast<size_t>(currentStep)],
                      position.fraction, attack, release);
}

inline std::array<float, stepCount> makeWaveform(Waveform waveform,
                                                 bool bipolar) noexcept
{
    std::array<float, stepCount> result {};
    const int preset = static_cast<int>(waveform);
    const bool doubled = (preset & 1) != 0;
    const int shape = preset / 2;
    const int period = doubled ? stepCount / 2 : stepCount;
    for (int step = 0; step < stepCount; ++step)
    {
        const int local = step % period;
        const float phase = static_cast<float>(local)
                          / static_cast<float>(period);
        float value = 0.0f;
        if (shape == 0)
            value = static_cast<float>(local) / static_cast<float>(period - 1);
        else if (shape == 1)
            value = 1.0f - static_cast<float>(local)
                          / static_cast<float>(period - 1);
        else if (shape == 2)
            value = 0.5f + 0.5f * std::sin(
                juce::MathConstants<float>::twoPi * phase);
        else if (shape == 3)
            value = 1.0f - std::abs(2.0f * phase - 1.0f);
        else if (shape == 4)
            value = phase < 0.25f ? 1.0f : 0.0f;
        else if (shape == 5)
            value = phase < 0.50f ? 1.0f : 0.0f;
        else
            value = phase < 0.75f ? 1.0f : 0.0f;
        result[static_cast<size_t>(step)] = bipolar
            ? juce::jlimit(0.0f, 1.0f, value)
            : 0.5f + 0.5f * juce::jlimit(0.0f, 1.0f, value);
    }
    return result;
}
}
