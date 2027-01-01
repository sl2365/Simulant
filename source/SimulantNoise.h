#pragma once
#include "SimulantMediaCommon.h"

namespace simulantfx::noise
{
enum Control : std::size_t { hiss, hum, frequency, buzz, staticAmount, crackle, rumble, tone, follow, attack, release, width, output, blend, profile, interference, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "noise_hiss", "HISS", "Noise Hiss", "Add broadband tape-style filtered hiss.", 0, 100, 1, 10, "%" },
    { "noise_hum", "HUM", "Noise Hum", "Add mains-frequency electrical hum.", 0, 100, 1, 0, "%" },
    { "noise_frequency", "FREQ", "Noise Hum Frequency", "Set the fundamental frequency of hum and buzz.", 40, 70, 1, 50, "Hz" },
    { "noise_buzz", "BUZZ", "Noise Buzz", "Add electrical buzz at harmonics of the mains frequency.", 0, 100, 1, 0, "%" },
    { "noise_staticAmount", "STATIC", "Noise Static", "Add intermittent broadband noise bursts.", 0, 100, 1, 0, "%" },
    { "noise_crackle", "CRACKLE", "Noise Crackle", "Add brief random surface impulses.", 0, 100, 1, 0, "%" },
    { "noise_rumble", "RUMBLE", "Noise Rumble", "Add low-frequency mechanical noise.", 0, 100, 1, 0, "%" },
    { "noise_tone", "TONE", "Noise Noise Tone", "Low-pass frequency of the generated noise.", 300, 18000, 10, 10000, "Hz" },
    { "noise_follow", "FOLLOW", "Noise Follow", "Blend constant noise toward input-envelope-dependent noise.", 0, 100, 1, 0, "%" },
    { "noise_attack", "ATTACK", "Noise Follow Attack", "Time for noise to follow increasing input level.", 1, 250, 1, 20, "ms" },
    { "noise_release", "RELEASE", "Noise Follow Release", "Time for noise to follow decreasing input level.", 5, 1000, 1, 150, "ms" },
    { "noise_width", "WIDTH", "Noise Noise Width", "Adjust stereo width of noise without changing input stereo width.", 0, 200, 1, 100, "%" },
    { "noise_output", "GAIN", "Noise Gain", "Trim the locally processed signal before blend.", -18, 18, 0.1f, 0, "dB" },
    { "noise_blend", "BLEND", "Noise Blend", "Blend incoming audio with the locally processed signal.", 0, 100, 1, 100, "%" },
    { "noise_profile", "PROFILE", "Noise Profile", "Choose the spectral and electrical character of the generated noise.", 0, 5, 1, 0, "" },
    { "noise_interference", "INTERF", "Noise Interference", "Add a modulated electronic whine with irregular-sounding mains-related pulsing.", 0, 100, 1, 0, "%" }
}};
inline constexpr std::array<const char*, 6> profileNames {{ "Neutral", "Tape", "Vinyl", "CRT", "Radio", "Machine" }};
// Creative noise-source models, not measurements of particular equipment.
struct Profile
{
    float hissHz, toneScale, hissGain, humGain, buzzGain, staticGain, crackleGain, rumbleGain, whineHz;
};
inline constexpr std::array<Profile, 6> profiles {{
    { 1100, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1250 },
    {  450, 0.65f, 1.25f, 0.65f, 0.50f, 0.65f, 0.45f, 0.65f,  680 },
    {  150, 0.38f, 0.90f, 0.45f, 0.50f, 0.70f, 1.55f, 1.65f,  350 },
    { 3800, 1.45f, 1.45f, 1.25f, 1.55f, 0.65f, 0.65f, 0.35f, 4100 },
    {  950, 0.20f, 1.65f, 0.75f, 1.25f, 1.70f, 1.15f, 0.25f, 1850 },
    { 2300, 0.85f, 0.60f, 1.55f, 1.70f, 1.20f, 1.15f, 1.80f,  220 }
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }
// Procedural electrical, surface and mechanical noise, with input following.
class Engine final
{
public:
    void prepare(double rateHz) noexcept
    {
        sr = media::rate(rateHz); smooth.prepare(sr);
        rumblePole = media::pole(sr, 85.0f);
        clickDecay = 1.0f - media::timePole(sr, 1.0f);
        burstPole = media::timePole(sr, 3.0f);
        reset(); setControls(defaults(), true);
    }
    void reset() noexcept { phase = 0; interferencePhase = 0; interferenceDrift = 0; envelope = 0; channels = {}; rng = {}; }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c, parameters);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == smooth.previous) return;
        smooth.previous = c; smooth.target = c;
        for (auto index : { hiss, hum, buzz, staticAmount, crackle, rumble, follow, width, blend, interference }) smooth.target[index] = media::pct(c[index]);
        const auto& model = profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        smooth.target[tone] = media::pole(sr, c[tone] * model.toneScale);
        shapeTarget = { media::pole(sr, model.hissHz), model.hissGain, model.humGain,
            model.buzzGain, model.staticGain, model.crackleGain, model.rumbleGain, model.whineHz };
        smooth.target[attack] = media::timePole(sr, c[attack]);
        smooth.target[release] = media::timePole(sr, c[release]);
        smooth.target[output] = media::gain(c[output]);
        if (immediate) { smooth.current = smooth.target; shape = shapeTarget; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; }
    }
    void process(float& left, float& right, bool stereoInput, float* noisePeak = nullptr) noexcept
    {
        smooth.tick(); const auto& c = smooth.current;
        for (std::size_t i = 0; i < shape.size(); ++i)
            shape[i] += smooth.coefficient * (shapeTarget[i] - shape[i]);
        const float dryL = left, dryR = right;
        const float level = std::max(std::abs(media::safe(left)), stereoInput ? std::abs(media::safe(right)) : 0.0f);
        envelope += (level > envelope ? c[attack] : c[release]) * (level - envelope);
        const float following = media::mix(1.0f, std::min(1.0f, envelope * 4.0f), c[follow]);
        media::advance(phase, c[frequency], sr);
        float electrical = c[hum] > 1.0e-6f ? .045f * c[hum] * shape[2] * media::sine(phase) : 0.0f;
        if (c[buzz] > 1.0e-6f)
            electrical += .025f * c[buzz] * shape[3] * (media::sine(phase * 2.0) + .5f * media::sine(phase * 3.0) + .25f * media::sine(phase * 5.0));
        // A separate band-limited electronic carrier: mains modulation plus
        // slow beating, independent of the hum/buzz and random noise streams.
        if (c[interference] > 1.0e-6f)
        {
            media::advance(interferenceDrift, 1.7, sr);
            const float drift = media::sine(interferenceDrift);
            const float mains = media::sine(phase);
            const double carrier = std::min(sr * .12, static_cast<double>(shape[7]) * (1.0 + .055 * drift + .018 * mains));
            media::advance(interferencePhase, carrier, sr);
            const float pulse = .55f + .25f * mains + .20f * drift;
            electrical += .085f * c[interference] * pulse * (media::sine(interferencePhase)
                + .22f * media::sine(interferencePhase * 2.0));
        }
        const auto noise = [&](std::size_t ch) noexcept
        {
            auto& s = channels[ch];
            const float white = rng.bipolar();
            s.hissLow += shape[0] * (white - s.hissLow);
            s.rumbleLow += rumblePole * (white - s.rumbleLow);
            if (s.burstRemaining > 0) --s.burstRemaining;
            else if (rng.unit() < c[staticAmount] * 9.0f / static_cast<float>(sr))
                s.burstRemaining = static_cast<int>(sr * (.01 + .09 * rng.unit()));
            s.burst += burstPole * ((s.burstRemaining > 0 ? 1.0f : 0.0f) - s.burst);
            if (rng.unit() < c[crackle] * 45.0f / static_cast<float>(sr)) s.click = rng.bipolar();
            s.click *= clickDecay;
            const float generated = electrical + .045f * c[hiss] * shape[1] * (white - s.hissLow)
                + .5f * c[rumble] * shape[6] * s.rumbleLow + .12f * c[staticAmount] * shape[4] * s.burst * white
                + .20f * c[crackle] * shape[5] * s.click;
            s.colour += c[tone] * (generated - s.colour);
            return s.colour * following;
        };
        float nL = noise(0), nR = stereoInput ? noise(1) : nL;
        if (stereoInput)
        {
            const float mid = .5f * (nL + nR), side = .5f * (nL - nR) * c[width];
            nL = mid + side; nR = mid - side;
        }
        if (noisePeak != nullptr)
            *noisePeak = std::max(std::abs(nL), std::abs(nR)) * c[output] * c[blend];
        left = media::mix(dryL, (dryL + nL) * c[output], c[blend]);
        right = stereoInput ? media::mix(dryR, (dryR + nR) * c[output], c[blend]) : left;
    }
private:
    struct Channel { float hissLow = 0, rumbleLow = 0, burst = 0, click = 0, colour = 0; int burstRemaining = 0; };
    std::array<Channel, 2> channels {};
    media::Smooth<count> smooth;
    media::Random rng;
    std::array<float, 8> shape {}, shapeTarget {};
    double sr = 44100, phase = 0, interferencePhase = 0, interferenceDrift = 0;
    float envelope = 0, rumblePole = 0, clickDecay = 0, burstPole = 0;
};
}
