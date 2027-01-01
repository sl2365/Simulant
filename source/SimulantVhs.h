#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace simulantfx::vhs
{
// Original audio-only approximation of linear and AFM Hi-Fi videotape.
enum Control : std::size_t
{
    mode, speed, drive, bandwidth, tracking, switching, jitter, hiss,
    dropout, compression, field, width, output, blend, format, deck, count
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
    { "vhs_mode", "MODE", "VHS Mode", "Select linear audio track or rotary-head Hi-Fi audio character.", 0, 1, 1, 0, "" },
    { "vhs_speed", "SPEED", "VHS Speed", "Choose SP, LP or EP recording speed; changes bandwidth and susceptibility to tracking errors.", 0, 2, 1, 0, "" },
    { "vhs_drive", "DRIVE", "VHS Drive", "Increase nonlinear recording and playback saturation.", 0, 100, 1, 10, "%" },
    { "vhs_bandwidth", "BANDWIDTH", "VHS Bandwidth", "Reduce the playback high-frequency bandwidth.", 0, 100, 1, 100, "%" },
    { "vhs_tracking", "TRACKING", "VHS Tracking", "Introduce periodic level instability and noise from poor tracking.", 0, 100, 1, 0, "%" },
    { "vhs_switch", "SWITCH", "VHS Head Switching", "Add field-synchronised head-switching buzz and signal discontinuities.", 0, 100, 1, 0, "%" },
    { "vhs_jitter", "JITTER", "VHS Jitter", "Introduce time-base instability and stereo playback jitter.", 0, 100, 1, 0, "%" },
    { "vhs_hiss", "HISS", "VHS Hiss", "Add filtered videotape background noise.", 0, 100, 1, 0, "%" },
    { "vhs_dropout", "DROPOUT", "VHS Dropout", "Introduce intermittent signal loss and recovery from tape defects.", 0, 100, 1, 0, "%" },
    { "vhs_compression", "COMP", "VHS Compression", "Increase level-dependent playback compression.", 0, 100, 1, 15, "%" },
    { "vhs_field", "FIELD", "VHS Field Rate", "Choose 50 Hz or 59.94 Hz field timing for periodic video-head artefacts.", 0, 1, 1, 0, "" },
    { "vhs_width", "WIDTH", "VHS Width", "Adjust stereo width from mono to exaggerated separation.", 0, 200, 1, 100, "%" },
    { "vhs_output", "GAIN", "VHS Gain", "Trim processed videotape playback before local blend.", -18, 18, 0.1f, 0, "dB" },
    { "vhs_blend", "BLEND", "VHS Blend", "Blend the incoming signal with simulated videotape playback.", 0, 100, 1, 100, "%" },
    { "vhs_format", "FORMAT", "VHS Format", "Select a videotape format character profile independently of audio mode and nominal speed.", 0, 4, 1, 0, "" },
    { "vhs_deck", "DECK", "VHS Deck", "Select playback electronics and mechanical condition character.", 0, 3, 1, 0, "" }
}};
inline constexpr std::array<const char*, 2> modeNames { "Linear", "Hi-Fi" };
inline constexpr std::array<const char*, 3> speedNames { "SP", "LP", "EP" };
inline constexpr std::array<const char*, 2> fieldNames { "50 Hz", "59.94 Hz" };
inline constexpr std::array<const char*, 5> formatNames { "VHS", "S-VHS", "VHS-C", "Video8", "Hi8" };
inline constexpr std::array<const char*, 4> deckNames { "Home", "Studio", "Portable", "Worn" };
// Original character profiles, not measured hardware or video encoder models.
// Bandwidth, bass loss, saturation, mechanical susceptibility, noise, stereo separation,
// broad midrange contour (additive), compression strength. Profiles deliberately
// retain distinguishable tonal/electronic character even with damage controls at zero.
using Profile = std::array<float, 8>;
inline constexpr std::array<Profile, 5> formats {{
    {{1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f,  0.00f, 1.00f}}, // VHS
    {{1.45f,  .50f,  .42f,  .76f,  .70f, 1.18f,  -.28f,  .55f}}, // S-VHS
    {{ .68f, 1.95f, 1.85f, 1.23f, 1.22f,  .74f,   .36f, 1.45f}}, // VHS-C
    {{ .43f, 3.10f, 2.80f, 1.10f, 1.30f,  .53f,   .62f, 1.85f}}, // Video8
    {{1.23f,  .82f,  .68f,  .88f,  .78f, 1.08f,   .25f,  .85f}}  // Hi8
}};
inline constexpr std::array<Profile, 4> decks {{
    {{1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f,  0.00f, 1.00f}}, // Home
    {{1.38f,  .44f,  .38f,  .60f,  .60f, 1.20f,  -.20f,  .48f}}, // Studio
    {{ .65f, 2.60f, 2.05f, 1.25f, 1.30f,  .68f,   .48f, 1.55f}}, // Portable
    {{ .42f, 1.75f, 2.65f, 1.40f, 1.60f,  .55f,  -.25f, 2.00f}}  // Worn
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept
{
    Controls c {};
    for (std::size_t i = 0; i < count; ++i) c[i] = parameters[i].initial;
    return c;
}

class Engine final
{
public:
    void prepare(double rate)
    {
        sampleRate = std::isfinite(rate) ? std::clamp(rate, 8000.0, 384000.0) : 44100.0;
        capacity = static_cast<std::size_t>(std::ceil(sampleRate * .016)) + 4;
        for (auto& ch : history) ch.assign(capacity, 0.0f);
        smoothing = coefficient(20.0f);
        noiseLow = coefficient(380.0f);
        noiseHigh = coefficient(9000.0f);
        contourLow = coefficient(350.0f);
        contourHigh = coefficient(2400.0f);
        attack = coefficient(70.0f);
        release = coefficient(5.0f);
        switchDecay = 1.0f - coefficient(420.0f);
        dropoutAttack = coefficient(350.0f);
        dropoutRelease = coefficient(22.0f);
        reset();
        setControls(defaults(), true);
    }
    // Invalidate history instead of clearing it in the audio callback.
    void reset() noexcept
    {
        position = valid = 0;
        fieldPhase = slowPhase = 0.0;
        pulse = dropoutLevel = 0.0f;
        dropoutRemaining = 0;
        rng = 0x71ac2b39u;
        channels = {};
    }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        for (std::size_t i = 0; i < count; ++i)
            c[i] = std::clamp(std::isfinite(c[i]) ? c[i] : parameters[i].initial,
                              parameters[i].minimum, parameters[i].maximum);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == lastControls) return;
        lastControls = c;
        target = c;
        target[mode] = std::round(c[mode]);
        target[speed] = std::round(c[speed]);
        for (std::size_t i = drive; i <= compression; ++i) target[i] *= .01f;
        target[field] = c[field] >= .5f ? 59.94f : 50.0f;
        target[width] *= .01f;
        target[output] = std::pow(10.0f, c[output] * .05f);
        target[blend] *= .01f;
        target[format] = std::round(c[format]);
        target[deck] = std::round(c[deck]);
        const auto& f = formats[static_cast<std::size_t>(target[format])];
        const auto& d = decks[static_cast<std::size_t>(target[deck])];
        for (std::size_t i = 0; i < targetProfile.size(); ++i)
            targetProfile[i] = f[i] * d[i];
        targetProfile[2] = std::min(4.0f, targetProfile[2]);
        targetProfile[6] = std::clamp(f[6] + d[6], -.65f, 1.0f);
        targetProfile[7] = std::min(2.5f, targetProfile[7]);
        const auto tapeSpeed = static_cast<std::size_t>(target[speed]);
        constexpr std::array<float, 3> linearHz { 9500.0f, 5700.0f, 3400.0f };
        constexpr std::array<float, 3> hifiHz { 19500.0f, 18500.0f, 17000.0f };
        const float maxHz = target[mode] > .5f ? hifiHz[tapeSpeed] : linearHz[tapeSpeed];
        const float bw = target[bandwidth];
        targetLowpass = coefficient(maxHz * targetProfile[0] * (.035f + .965f * bw * bw));
        targetHighpass = coefficient((target[mode] > .5f ? 15.0f : 75.0f + 20.0f * target[speed]) * targetProfile[1]);
        if (immediate) { current = target; profile = targetProfile; lowpass = targetLowpass; highpass = targetHighpass; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) current[i]=target[i]; if(hard[bandwidth]||hard[mode]||hard[speed]) lowpass=targetLowpass; if(hard[mode]||hard[speed]) highpass=targetHighpass; }
    }
    // Current dropout contribution to wet-path attenuation, before local blend.
    float displayDropout() const noexcept { return .97f * current[dropout] * dropoutLevel; }
    void process(float& left, float& right, bool stereo) noexcept
    {
        if (capacity == 0) return;
        for (std::size_t i = 0; i < count; ++i) current[i] += smoothing * (target[i] - current[i]);
        for (std::size_t i = 0; i < profile.size(); ++i) profile[i] += smoothing * (targetProfile[i] - profile[i]);
        lowpass += smoothing * (targetLowpass - lowpass);
        highpass += smoothing * (targetHighpass - highpass);
        const float dryL = left, dryR = right;
        history[0][position] = safe(dryL);
        history[1][position] = stereo ? safe(dryR) : history[0][position];
        fieldPhase += static_cast<double>(current[field]) / sampleRate;
        if (fieldPhase >= 1.0) { fieldPhase -= 1.0; pulse = 1.0f; }
        slowPhase += (.73 + .22 * current[speed]) / sampleRate;
        if (slowPhase >= 1.0) slowPhase -= 1.0;
        const float fieldWave = triangle(fieldPhase);
        const float slowWave = triangle(slowPhase);
        const float vulnerability = std::min(2.0f, (.65f + .175f * current[speed] + .25f * current[mode]) * profile[3]);
        const float damage = current[dropout] * current[dropout];
        if (dropoutRemaining > 0) --dropoutRemaining;
        else if (current[dropout] > 1.0e-5f && random01() < current[dropout] * (8.0f + 5.0f * current[speed] + 5.0f * damage) * vulnerability / static_cast<float>(sampleRate))
            dropoutRemaining = static_cast<int>(sampleRate * (.003 + (.045 + .075 * damage) * random01()));
        const float dropoutTarget = dropoutRemaining > 0 ? 1.0f : 0.0f;
        dropoutLevel += (dropoutTarget > dropoutLevel ? dropoutAttack : dropoutRelease) * (dropoutTarget - dropoutLevel);
        const float trackingLoss = current[tracking] * vulnerability * (.12f + .38f * fieldWave + .18f * slowWave);
        const float switchDepth = current[switching] * (.45f + .55f * current[mode]);
        const float gain = std::max(0.025f, 1.0f - trackingLoss - (.40f + .40f * current[switching]) * switchDepth * pulse
                                      - .97f * current[dropout] * dropoutLevel);
        const auto playback = [&](std::size_t ch) noexcept
        {
            auto& state = channels[ch];
            const float stereoPhase = ch == 0 ? fieldWave : 1.0f - fieldWave;
            const float delay = current[jitter] * static_cast<float>(sampleRate) * (.0035f + .004f * current[jitter] * current[jitter])
                                * (.70f * slowWave + .30f * stereoPhase) * vulnerability;
            float x = read(ch, delay);
            state.dc += highpass * (x - state.dc);
            x -= state.dc;
            state.envelope += (std::abs(x) > state.envelope ? attack : release) * (std::abs(x) - state.envelope);
            const float comp = current[compression] * (1.0f + .7f * current[mode]) * profile[7];
            const float compExtra = std::max(0.0f, current[compression] - .15f);
            x /= 1.0f + comp * state.envelope * (1.6f + 2.8f * compExtra * compExtra);
            // Increase upper-range saturation without a large uncompensated gain jump.
            const float extra = std::max(0.0f, current[drive] - .10f);
            const float pre = 1.0f + 4.0f * extra * extra;
            const float saturation = current[drive] * (1.5f - .6f * current[mode]) * profile[2];
            x *= pre;
            x /= (1.0f + saturation * std::abs(x)) * (1.0f + .45f * (pre - 1.0f));
            state.lp1 += lowpass * (x - state.lp1);
            state.lp2 += lowpass * (state.lp1 - state.lp2);
            state.midLow += contourLow * (state.lp2 - state.midLow);
            state.midHigh += contourHigh * (state.lp2 - state.midHigh);
            const float coloured = state.lp2 + profile[6] * (state.midHigh - state.midLow);
            const float noise = random01() * 2.0f - 1.0f;
            state.noiseDc += noiseLow * (noise - state.noiseDc);
            state.noiseLp += noiseHigh * ((noise - state.noiseDc) - state.noiseLp);
            const float noiseAmount = std::min(.22f, profile[4] * (.035f * current[hiss] * (1.0f - .55f * current[mode])
                * (1.0f + 2.5f * current[hiss] * current[hiss])
                + .065f * current[tracking] * pulse * vulnerability * (1.0f + current[tracking])));
            return gain * coloured + noiseAmount * state.noiseLp
                + switchDepth * pulse * (.025f + .015f * (2.0f * stereoPhase - 1.0f)) * (1.0f + 2.0f * current[switching]);
        };
        float wetL = playback(0);
        float wetR = stereo ? playback(1) : wetL;
        if (stereo)
        {
            const float mid = (wetL + wetR) * .5f;
            const float side = (wetL - wetR) * .5f * current[width] * std::min(1.0f, (.55f + .45f * current[mode]) * profile[5]);
            wetL = mid + side; wetR = mid - side;
        }
        const float wetGain = current[output] * current[blend];
        const float dryGain = 1.0f - current[blend];
        left = dryGain * dryL + wetGain * wetL;
        right = stereo ? dryGain * dryR + wetGain * wetR : left;
        pulse *= switchDecay;
        if (pulse < 1.0e-12f) pulse = 0.0f;
        if (++position == capacity) position = 0;
        if (valid < capacity - 1) ++valid;
    }
private:
    struct Channel { float dc = 0, lp1 = 0, lp2 = 0, envelope = 0, noiseDc = 0, noiseLp = 0, midLow = 0, midHigh = 0; };
    std::array<Channel, 2> channels {};
    std::array<std::vector<float>, 2> history;
    Controls current {}, target {}, lastControls {};
    Profile profile {}, targetProfile {};
    std::size_t capacity = 0, position = 0, valid = 0;
    double sampleRate = 44100.0, fieldPhase = 0.0, slowPhase = 0.0;
    std::uint32_t rng = 0x71ac2b39u;
    float smoothing = 0, lowpass = 0, targetLowpass = 0, highpass = 0, targetHighpass = 0;
    float noiseLow = 0, noiseHigh = 0, attack = 0, release = 0, switchDecay = 0;
    float contourLow = 0, contourHigh = 0;
    float dropoutAttack = 0, dropoutRelease = 0, pulse = 0, dropoutLevel = 0;
    int dropoutRemaining = 0;
    float coefficient(float hz) const noexcept
    {
        return static_cast<float>(1.0 - std::exp(-6.283185307179586 * std::clamp(static_cast<double>(hz), .1, sampleRate * .45) / sampleRate));
    }
    static float triangle(double phase) noexcept { return static_cast<float>(1.0 - std::abs(2.0 * phase - 1.0)); }
    static float safe(float x) noexcept { return std::clamp(std::isfinite(x) ? x : 0.0f, -64.0f, 64.0f); }
    float random01() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng >> 8) * (1.0f / 16777216.0f);
    }
    float read(std::size_t ch, float delay) const noexcept
    {
        delay = std::clamp(delay, 0.0f, static_cast<float>(std::min(valid, capacity - 2)));
        const auto whole = static_cast<std::size_t>(delay);
        const float fraction = delay - static_cast<float>(whole);
        const auto a = whole <= position ? position - whole : capacity - (whole - position);
        if (fraction <= 0.0f) return history[ch][a];
        const auto b = a == 0 ? capacity - 1 : a - 1;
        return history[ch][a] + fraction * (history[ch][b] - history[ch][a]);
    }
};
}
