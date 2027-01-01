#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace simulantfx::tape
{
// Compact recording/playback model. These are independently designed tonal
// profiles, not calibrated emulations of specific commercial machines.
enum Control : std::size_t
{
    formula, speed, drive, bias, hysteresis, bump, gap,
    azimuth, crosstalk, recordEq, playbackEq, noiseReduction, output, blend,
    machine, calibration, count
};
struct Parameter
{
    const char* id;
    const char* label;
    const char* name;
    const char* help;
    float minimum, maximum, interval, initial;
    const char* unit;
};
inline constexpr std::array<Parameter, count> parameters {{
    { "tape_formula", "FORMULA", "Tape Formula", "Choose independent reel or cassette magnetic formulation; changes sensitivity, coercivity, knee and treble response.", 0, 6, 1, 1, "" },
    { "tape_speed", "SPEED", "Tape Speed", "Auto uses the machine nominal speed; manual speeds change head response, not pitch.", 0, 7, 1, 0, "" },
    { "tape_drive", "DRIVE", "Tape Drive", "Increase the recording level into magnetic saturation.", 0, 24, 0.1f, 6, "dB" },
    { "tape_bias", "BIAS", "Tape Bias", "Under/over-bias changes coercivity, asymmetry and treble; outer settings exaggerate coloration.", -100, 100, 1, 0, "%" },
    { "tape_hysteresis", "HYST", "Tape Hysteresis", "Adjust magnetic memory across two grain populations, from gentle coloration to pronounced hysteresis.", 0, 100, 1, 25, "%" },
    { "tape_bump", "BUMP", "Tape Head Bump", "Adjust the speed-dependent, machine-specific low-frequency head resonance.", 0, 100, 1, 25, "%" },
    { "tape_gap", "GAP", "Tape Head Gap", "Increase two-stage high-frequency playback gap loss; slower tape loses more treble.", 0, 100, 1, 25, "%" },
    { "tape_azimuth", "AZIMUTH", "Tape Azimuth", "Head misalignment causes treble loss in mono and stereo, plus signed stereo timing skew.", -180, 180, 1, 0, "us" },
    { "tape_crosstalk", "X-TALK", "Tape Crosstalk", "Leak the opposite channel into the recording; no effect on mono audio.", 0, 100, 1, 0, "%" },
    { "tape_recordEq", "REC EQ", "Tape Record EQ", "Adjust high-frequency emphasis before magnetic recording.", -12, 12, 0.1f, 0, "dB" },
    { "tape_playbackEq", "PLAY EQ", "Tape Playback EQ", "Adjust high-frequency emphasis after playback.", -12, 12, 0.1f, 0, "dB" },
    { "tape_nr", "NR", "Tape Noise Reduction", "Apply level-dependent treble pre-emphasis and complementary playback de-emphasis.", 0, 100, 1, 0, "%" },
    { "tape_output", "GAIN", "Tape Gain", "Trim the processed tape signal before local blend.", -18, 18, 0.1f, 0, "dB" },
    { "tape_blend", "BLEND", "Tape Blend", "Blend the incoming signal with the tape recording/playback signal.", 0, 100, 1, 100, "%" },
    { "tape_machine", "MACHINE", "Tape Machine", "Select independent transport and head geometry, bandwidth, bass response and electronic headroom.", 0, 8, 1, 0, "" },
    { "tape_calibration", "CAL", "Tape Calibration", "Adjust nominal recording reference level and magnetic compression with reference-level compensation.", -6, 6, 0.1f, 0, "dB" }
}};
inline constexpr std::array<const char*, 7> formulaNames { "Vintage", "Studio", "High Out", "Ferric", "Chrome", "FeCr", "Metal" };
inline constexpr std::array<const char*, 9> machineNames { "Studio", "Vintage", "Mastering", "Consumer", "Cassette", "4-Track", "Microcass.", "Tape Loop", "Custom" };
inline constexpr std::array<const char*, 8> speedNames { "Auto", "0.47 ips", "0.94 ips", "1.875 ips", "3.75 ips", "7.5 ips", "15 ips", "30 ips" };
inline constexpr std::array<float, 8> speeds { 0.0f, 0.46875f, 0.9375f, 1.875f, 3.75f, 7.5f, 15.0f, 30.0f };
// Nominal speed, magnetic/electronic sensitivity, head bandwidth at nominal
// speed, bass rolloff, bump frequency and amount, native stereo leakage,
// record pre-emphasis and gap-loss scaling. Original class-level profiles;
// neither measured decks nor licensed emulations.
struct MachineProfile { float ips, gain, bandwidth, lowCut, bumpHz, bumpAmount, bleed, preEmphasis, gapScale; };
inline constexpr std::array<MachineProfile, 9> machines {{
    {15,      1.00f, 24000,  8,  65, 0.06f, 0.002f, 1.00f, 1.00f},
    {7.5f,    1.25f, 15500, 22,  95, 0.28f, 0.012f, 1.08f, 0.90f},
    {30,      0.74f, 30000,  5,  44, 0.02f, 0.001f, 1.00f, 1.25f},
    {3.75f,   1.38f, 10500, 38, 105, 0.30f, 0.035f, 1.12f, 0.82f},
    {1.875f,  1.18f, 14500, 34,  85, 0.13f, 0.028f, 1.22f, 2.70f},
    {3.75f,   1.32f, 18500, 28, 100, 0.18f, 0.045f, 1.30f, 2.20f},
    {0.9375f, 1.65f,  3800,145, 155, 0.22f, 0.100f, 1.32f, 1.40f},
    {7.5f,    1.52f,  7800, 55, 120, 0.44f, 0.060f, 1.16f, 0.72f},
    {15,      1.00f, 32000,  3,  65, 0.00f, 0.000f, 1.00f, 1.00f}
}};
// Formulation is independent of machine: sensitivity, coercivity,
// retained magnetic fraction, saturation-knee shape, treble retention.
struct FormulaProfile { float sensitivity, coercivity, remanence, knee, treble; };
inline constexpr std::array<FormulaProfile, 7> formulations {{
    {1.32f, 1.25f, 1.15f, 0.20f, 0.78f},
    {1.00f, 1.00f, 1.00f, 0.45f, 1.00f},
    {0.72f, 0.72f, 0.78f, 0.70f, 1.12f},
    {1.42f, 1.35f, 1.22f, 0.14f, 0.73f},
    {0.94f, 1.18f, 0.95f, 0.62f, 1.12f},
    {1.10f, 1.08f, 1.10f, 0.36f, 0.93f},
    {0.60f, 0.80f, 0.68f, 0.88f, 1.28f}
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept
{
    Controls result {};
    for (std::size_t i = 0; i < count; ++i) result[i] = parameters[i].initial;
    return result;
}

// Original 63-tap causal minimum-phase FIR. Passband to 0.45 * host
// rate; stopband from 0.55 * host rate. Polyphase conversion around
// the nonlinear stage only; no fixed lookahead or PDC.
struct MagneticResampler
{
    static constexpr std::array<float, 63> kernel {{
        2.0212963311e-02f, 1.0601795374e-01f, 2.6805479650e-01f, 4.0030695220e-01f, 3.3676290975e-01f,
        6.6278304274e-02f, -1.7455740452e-01f, -1.5189357773e-01f, 5.2239890405e-02f, 1.3920547543e-01f,
        1.1597183212e-02f, -1.0780205097e-01f, -4.1198076338e-02f, 7.8026472917e-02f, 5.2736410426e-02f,
        -5.4128835256e-02f, -5.4992723789e-02f, 3.6051129578e-02f, 5.2589740859e-02f, -2.2764619006e-02f,
        -4.7975478761e-02f, 1.3193968549e-02f, 4.2462063738e-02f, -6.4371614342e-03f, -3.6752698856e-02f,
        1.7975084385e-03f, 3.1229663124e-02f, 1.2549788715e-03f, -2.6106630235e-02f, -3.1421055061e-03f,
        2.1521808390e-02f, 4.4807956749e-03f, -1.6490032989e-02f, -3.1360694861e-03f, 1.5216381927e-02f,
        5.1972804670e-03f, -1.1024219172e-02f, -4.8535785312e-03f, 7.8944177008e-03f, 3.9501038392e-03f,
        -5.6778157663e-03f, -3.0111590705e-03f, 4.0986982534e-03f, 2.1936887978e-03f, -2.9588028664e-03f,
        -1.5337559239e-03f, 2.1258041054e-03f, 1.0260228638e-03f, -1.5126029240e-03f, -6.4983223442e-04f,
        1.0592464871e-03f, 3.8224546965e-04f, -7.2488116837e-04f, -2.0095014360e-04f, 4.8118616830e-04f,
        8.4439830181e-05f, -3.0086799399e-04f, -4.3350748951e-05f, 2.5295835769e-04f, -1.2130816197e-04f,
        -1.9422213536e-05f, 2.2524235981e-05f, 4.0438910963e-06f
    }};
    using History = std::array<float, 32>;
    History input {}, even {}, odd {};
    static void push(History& h, float x) noexcept
    {
        std::move_backward(h.begin(), h.end() - 1, h.end());
        h[0] = x;
    }
    static float dot(const History& h, std::size_t phase) noexcept
    {
        float sum = 0;
        for (std::size_t i = phase; i < kernel.size(); i += 2)
            sum += kernel[i] * h[i / 2];
        return sum;
    }
    template<class Nonlinear>
    float process(float x, Nonlinear&& nonlinear) noexcept
    {
        push(input, x);
        const float a = nonlinear(2.0f * dot(input, 0));
        const float b = nonlinear(2.0f * dot(input, 1));
        push(even, a);
        push(odd, b);
        return dot(odd, 0) + dot(even, 1);
    }
};

class Engine final
{
public:
    void prepare(double rate) noexcept
    {
        sampleRate = std::isfinite(rate) ? std::clamp(rate, 8000.0, 384000.0) : 44100.0;
        oversample = sampleRate <= 96000.0;
        smoothing = coefficient(20.0f);
        dcCoefficient = coefficient(7.0f);
        envelopeCoefficient = coefficient(12.0f);
        recordSplit = coefficient(2200.0f);
        playbackSplit = coefficient(2200.0f);
        reset();
        setControls(defaults(), true);
    }
    void reset() noexcept
    {
        channels = {};
        writePosition = 0;
    }
    // Called once per audio block, only when the module is active/fading.
    // Coefficients and gains are computed outside the sample loop.
    void setControls(Controls controls, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        for (std::size_t i = 0; i < count; ++i)
            controls[i] = std::clamp(std::isfinite(controls[i]) ? controls[i] : parameters[i].initial,
                                     parameters[i].minimum, parameters[i].maximum);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && controls == lastControls) return;
        lastControls = controls;
        const auto& medium = formulations[static_cast<std::size_t>(std::lround(controls[formula]))];
        const auto& deck = machines[static_cast<std::size_t>(std::lround(controls[machine]))];
        const auto manualSpeed = speeds[static_cast<std::size_t>(std::lround(controls[speed]))];
        const float ips = manualSpeed > 0.0f ? manualSpeed : deck.ips;
        const float speedRatio = ips / deck.ips;
        const float calibrationGain = dbGain(controls[calibration]);
        const float recordingGain = dbGain(controls[drive]) * calibrationGain * medium.sensitivity * deck.gain;
        target[recordGain] = recordingGain;
        const float biasSetting = controls[bias] * 0.01f;
        // Audio-domain under/over-bias approximation, not an AC oscillator.
        const float biasOuter = std::max(0.0f, (std::abs(biasSetting) - 0.25f) / 0.75f);
        const float biasCreative = biasOuter * biasOuter;
        const float signedCreative = std::copysign(biasCreative, biasSetting);
        target[kneeShape] = std::clamp(medium.knee + 0.12f * biasSetting + 0.23f * signedCreative, 0.0f, 1.0f);
        // Calibration shifts the nominal input reference around -12 dBFS;
        // match that reference at the magnetic stage (not the final EQ).
        const float reference = 0.25f / calibrationGain;
        target[compensation] = reference / magneticCurve(reference * recordingGain, target[kneeShape]);
        target[machineBandwidth] = coefficient(deck.bandwidth * speedRatio * medium.treble);
        target[machineBass] = coefficient(deck.lowCut * std::sqrt(speedRatio));
        target[biasOffset] = biasSetting * 0.20f + 0.45f * signedCreative;
        const float hystOuter = std::max(0.0f, (controls[hysteresis] - 25.0f) / 75.0f);
        const float hystCreative = hystOuter * hystOuter;
        // Scale the extra coercive width with recording level so the effect
        // is not lost when the magnetic curve is driven into saturation.
        target[loopWidth] = std::min(2.5f, (controls[hysteresis] * 0.0035f
                            + hystCreative * (0.22f + 0.05f * recordingGain))
                            * medium.coercivity * (1.0f - 0.40f * biasSetting));
        target[memoryMix] = std::min(0.72f, (controls[hysteresis] * 0.0045f
                            + 0.17f * hystCreative) * medium.remanence);
        // Fixed head contour wavelength; bound resonance to useful bass range.
        target[bumpGain] = deck.bumpAmount + controls[bump] * 0.009f;
        const float centre = std::clamp(deck.bumpHz * speedRatio, 18.0f, 350.0f);
        constexpr std::array<float, 9> headQ {0.85f, 1.10f, 0.70f, 1.05f, 0.90f, 1.15f, 1.25f, 1.40f, 0.80f};
        const float q = headQ[static_cast<std::size_t>(std::lround(controls[machine]))];
        target[bumpG] = static_cast<float>(std::tan(3.141592653589793 * centre / sampleRate));
        target[bumpK] = 1.0f / q;
        const float baseGapHz = (17000.0f * ips / 15.0f) * deck.gapScale / (0.35f + controls[gap] * 0.034f);
        const float gapOuter = std::max(0.0f, (controls[gap] - 25.0f) / 75.0f);
        // Do not further narrow already severely bandwidth-limited tape.
        const float gapHz = std::min(baseGapHz, std::max(650.0f,
                            baseGapHz / (1.0f + 2.0f * gapOuter * gapOuter)));
        // Two poles approximate finite-gap loss without sinc sidelobes.
        target[gapCoefficient] = coefficient(gapHz * 1.55377f);
        target[gapAmount] = controls[gap] * 0.01f;
        target[delayLeft] = static_cast<float>(sampleRate * 0.000001) * std::max(0.0f, -controls[azimuth]);
        target[delayRight] = static_cast<float>(sampleRate * 0.000001) * std::max(0.0f, controls[azimuth]);
        // Approximate finite-track aperture loss from head tilt independently
        // of the signed inter-channel delay. Also works on a mono track.
        const float az = std::abs(controls[azimuth]) / 180.0f;
        target[azimuthAmount] = 0.90f * az * az;
        target[azimuthCoefficient] = coefficient(1.0f / (3.14159265f * std::max(1.0e-6f, az * 0.00018f)));
        target[leakage] = deck.bleed + controls[crosstalk] * 0.003f;
        target[recShelf] = dbGain(controls[recordEq]) * deck.preEmphasis
                           * (1.0f - 0.24f * std::max(0.0f, biasSetting) - 0.10f * std::min(0.0f, biasSetting)
                              - 0.46f * std::max(0.0f, signedCreative) - 0.40f * std::min(0.0f, signedCreative));
        target[playShelf] = dbGain(controls[playbackEq]);
        target[nrAmount] = controls[noiseReduction] * 0.02f;
        target[outputGain] = dbGain(controls[output]);
        target[wetMix] = controls[blend] * 0.01f;
        if (immediate)
        {
            current = target;
            // Called after reset: initialise the magnetic state at the bias
            // point, so even a strongly biased fresh instance is silent.
            for (auto& state : channels) state.magneticSoft = state.magneticHard = current[biasOffset];
        }
        else
        {
            const auto snap=[&](Coefficient c,bool enabled){if(enabled) current[c]=target[c];};
            const bool model=hard[formula]||hard[machine], level=hard[drive]||hard[calibration]||model;
            const bool speedChange=hard[speed]||hard[machine];
            snap(recordGain,level); snap(compensation,level||hard[bias]); snap(kneeShape,model||hard[bias]);
            snap(biasOffset,hard[bias]); snap(loopWidth,hard[hysteresis]||level); snap(memoryMix,hard[hysteresis]||model);
            snap(machineBandwidth,speedChange||model); snap(machineBass,speedChange);
            snap(bumpGain,hard[bump]||hard[machine]); snap(bumpG,speedChange); snap(bumpK,hard[machine]);
            snap(gapCoefficient,hard[gap]||speedChange); snap(gapAmount,hard[gap]);
            for(auto c:{delayLeft,delayRight,azimuthAmount,azimuthCoefficient}) snap(c,hard[azimuth]);
            snap(leakage,hard[crosstalk]||hard[machine]); snap(recShelf,hard[recordEq]||hard[bias]||hard[machine]);
            snap(playShelf,hard[playbackEq]); snap(nrAmount,hard[noiseReduction]); snap(outputGain,hard[output]); snap(wetMix,hard[blend]);
        }
    }
    void process(float& left, float& right, bool stereo) noexcept
    {
        for (std::size_t i = 0; i < current.size(); ++i)
            current[i] += smoothing * (target[i] - current[i]);
        const float dryL = left, dryR = right;
        const float bumpA = 1.0f / (1.0f + current[bumpG] * (current[bumpG] + current[bumpK]));
        const float biasReference = magneticCurve(current[biasOffset], current[kneeShape]);
        float wetL = recordAndPlay(left, channels[0], biasReference, bumpA);
        float wetR = stereo ? recordAndPlay(right, channels[1], biasReference, bumpA) : wetL;
        if (stereo)
        {
            wetL = delay(wetL, channels[0], current[delayLeft]);
            wetR = delay(wetR, channels[1], current[delayRight]);
            const float originalL = wetL;
            wetL += current[leakage] * (wetR - wetL);
            wetR += current[leakage] * (originalL - wetR);
            writePosition = (writePosition + 1) % delaySize;
        }
        const auto mix = current[wetMix];
        // A fully dry local blend is an exact no-op.
        const auto blendSample = [mix](float dry, float wet) noexcept
        {
            if (mix <= 0.0f) return dry;
            if (mix >= 1.0f) return wet;
            return dry + mix * (wet - dry);
        };
        left = blendSample(dryL, wetL * current[outputGain]);
        right = stereo ? blendSample(dryR, wetR * current[outputGain]) : left;
    }
private:
    static constexpr std::size_t delaySize = 128; // >= 180 us at 384 kHz + interpolation.
    struct Channel
    {
        float recLow = 0, playLow = 0, envelope = 0, magneticSoft = 0, magneticHard = 0;
        float gapLow = 0, gapLow2 = 0, azimuthLow = 0, bumpIc1 = 0, bumpIc2 = 0, dc = 0, deckLow = 0, deckHigh = 0;
        MagneticResampler resampler {};
        std::array<float, delaySize> history {};
    };
    enum Coefficient : std::size_t
    {
        recordGain, compensation, biasOffset, loopWidth, memoryMix,
        kneeShape, machineBandwidth, machineBass,
        bumpGain, bumpG, bumpK, gapCoefficient, gapAmount,
        delayLeft, delayRight, azimuthAmount, azimuthCoefficient, leakage, recShelf, playShelf, nrAmount,
        outputGain, wetMix, coefficientCount
    };
    std::array<Channel, 2> channels {};
    std::array<float, coefficientCount> target {}, current {};
    Controls lastControls {};
    double sampleRate = 44100.0;
    bool oversample = true;
    float smoothing = 0, dcCoefficient = 0, envelopeCoefficient = 0;
    float recordSplit = 0, playbackSplit = 0;
    std::size_t writePosition = 0;
    float coefficient(float hz) const noexcept
    {
        const double f = std::clamp(static_cast<double>(hz), 0.1, sampleRate * 0.45);
        return static_cast<float>(1.0 - std::exp(-6.283185307179586 * f / sampleRate));
    }
    static float dbGain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }
    static float lowpass(float x, float& state, float coefficientValue) noexcept
    {
        state += coefficientValue * (x - state);
        return state;
    }
    static float saturate(float x) noexcept
    {
        // Bounded odd rational soft saturation with zero slope at the rails.
        x = std::clamp(x, -3.0f, 3.0f);
        const float square = x * x;
        return x * (27.0f + square) / (27.0f + 9.0f * square);
    }
    static float magneticCurve(float x, float knee) noexcept
    {
        const float rational = saturate(x);
        const float algebraic = x / std::sqrt(1.0f + x * x);
        return rational + knee * (algebraic - rational);
    }
    float recordAndPlay(float input, Channel& state, float biasReference, float bumpA) noexcept
    {
        input = std::clamp(std::isfinite(input) ? input : 0.0f, -64.0f, 64.0f);
        const float low = lowpass(input, state.recLow, recordSplit);
        const float high = input - low;
        const float envelope = lowpass(std::abs(high), state.envelope, envelopeCoefficient);
        // Complementary dynamic treble emphasis. Not a calibrated Dolby/dbx codec.
        const float emphasis = 1.0f + current[nrAmount] / (1.0f + 12.0f * envelope);
        const float x = (low + high * current[recShelf] * emphasis) * current[recordGain];
        const auto magnetic = [&](float sample) noexcept
        {
            const float biased = sample + current[biasOffset];
            // Two grain populations with different switching thresholds.
            const float soft = current[loopWidth] * 0.55f;
            const float hard = current[loopWidth] * 1.65f;
            state.magneticSoft = std::clamp(state.magneticSoft, biased - soft, biased + soft);
            state.magneticHard = std::clamp(state.magneticHard, biased - hard, biased + hard);
            const float reversible = magneticCurve(biased, current[kneeShape]);
            const float memoryDelta = 0.65f * (magneticCurve(state.magneticSoft, current[kneeShape]) - reversible)
                                    + 0.35f * (magneticCurve(state.magneticHard, current[kneeShape]) - reversible);
            return ((reversible - biasReference) + current[memoryMix] * memoryDelta)
                   * current[compensation];
        };
        float y = oversample ? state.resampler.process(x, magnetic) : magnetic(x);
        y = lowpass(y, state.deckHigh, current[machineBandwidth]);
        y -= lowpass(y, state.deckLow, current[machineBass]);
        const float gapSignal = lowpass(lowpass(y, state.gapLow, current[gapCoefficient]),
                                        state.gapLow2, current[gapCoefficient]);
        y += current[gapAmount] * (gapSignal - y);
        const float azimuthSignal = lowpass(y, state.azimuthLow, current[azimuthCoefficient]);
        y += current[azimuthAmount] * (azimuthSignal - y);
        // Topology-preserving SVF: bandpass normalized to unity at centre.
        const float g = current[bumpG];
        const float v1 = bumpA * (state.bumpIc1 + g * (y - state.bumpIc2));
        const float v2 = state.bumpIc2 + g * v1;
        state.bumpIc1 = 2.0f * v1 - state.bumpIc1;
        state.bumpIc2 = 2.0f * v2 - state.bumpIc2;
        y += current[bumpGain] * current[bumpK] * v1;
        const float playbackLow = lowpass(y, state.playLow, playbackSplit);
        y = playbackLow + (y - playbackLow) * current[playShelf] / emphasis;
        return y - lowpass(y, state.dc, dcCoefficient);
    }
    float delay(float value, Channel& state, float samples) noexcept
    {
        state.history[writePosition] = value;
        const auto whole = static_cast<std::size_t>(samples);
        const float fraction = samples - static_cast<float>(whole);
        const auto index = (writePosition + delaySize - whole) % delaySize;
        const auto previous = (index + delaySize - 1) % delaySize;
        return state.history[index] + fraction * (state.history[previous] - state.history[index]);
    }
};
}
