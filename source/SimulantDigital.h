#pragma once
#include "SimulantMediaCommon.h"

namespace simulantfx::digital
{
enum Control : std::size_t { bits, rate, dither, jitter, alias, hold, drive, bias, error, glitch, tone, spread, output, blend, profile, compand, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "digital_bits", "BITS", "Digital Bit Depth", "Set the quantiser resolution.", 2, 24, 1, 12, "bit" },
    { "digital_rate", "RATE", "Digital Sample Rate", "Set the nominal sample-and-hold sampling frequency.", 100, 48000, 10, 16000, "Hz" },
    { "digital_dither", "DITHER", "Digital Dither", "Add triangular dither before quantisation.", 0, 100, 1, 0, "%" },
    { "digital_jitter", "JITTER", "Digital Clock Jitter", "Randomise the sampling intervals.", 0, 100, 1, 0, "%" },
    { "digital_alias", "ALIAS", "Digital Aliasing", "Blend anti-alias filtering toward unfiltered sampling.", 0, 100, 1, 70, "%" },
    { "digital_hold", "HOLD", "Digital Hold", "Blend interpolated reconstruction toward hard sample-and-hold.", 0, 100, 1, 100, "%" },
    { "digital_drive", "DRIVE", "Digital Input Drive", "Apply soft input saturation before sampling.", 0, 100, 1, 0, "%" },
    { "digital_bias", "BIAS", "Digital Quantiser Bias", "Shift the quantiser thresholds asymmetrically.", -100, 100, 1, 0, "%" },
    { "digital_error", "ERROR", "Digital Bit Errors", "Introduce occasional bit flips in the quantised samples.", 0, 100, 1, 0, "%" },
    { "digital_glitch", "GLITCH", "Digital Glitch", "Introduce intermittent repeated held samples.", 0, 100, 1, 0, "%" },
    { "digital_tone", "TONE", "Digital Reconstruction Tone", "Low-pass filter the reconstructed signal.", 500, 20000, 10, 20000, "Hz" },
    { "digital_spread", "SPREAD", "Digital Clock Spread", "Decouple stereo sampling clocks.", 0, 100, 1, 0, "%" },
    { "digital_output", "GAIN", "Digital Gain", "Trim the locally processed signal.", -18, 18, 0.1f, 0, "dB" },
    { "digital_blend", "BLEND", "Digital Blend", "Mix the local dry and processed signal.", 0, 100, 1, 100, "%" },
    { "digital_profile", "PROFILE", "Digital Profile", "Select creative converter clock, filtering and reconstruction characteristics.", 0, 5, 1, 0, "" },
    { "digital_compand", "COMPAND", "Digital Companding", "Redistribute quantisation steps toward quiet signals; most audible at low bit depths.", 0, 100, 1, 0, "%" }
}};
inline constexpr std::array<const char*, 6> profileNames {{ "Neutral", "Sampler", "Arcade", "Voice", "Converter", "Codec" }};
// Original creative models, not calibrated emulations of specific hardware.
struct Profile { float clockScale, aliasScale, holdScale, toneCeiling, companding; };
inline constexpr std::array<Profile, 6> profiles {{
    { 1.00f, 1.00f, 1.00f, 20000, 0.0f },
    { 0.82f, 1.15f, 0.90f, 10000, 0.0f },
    { 0.50f, 1.40f, 1.00f,  7500, 0.0f },
    { 0.50f, 0.25f, 0.55f,  3400, 12.0f },
    { 1.25f, 0.35f, 0.25f, 13000, 0.0f },
    { 0.75f, 0.65f, 0.65f,  6000, 4.0f }
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }

class Engine final
{
public:
    void prepare(double rateHz) noexcept
    {
        sr = media::rate(rateHz); smooth.prepare(sr); reset(); setControls(defaults(), true);
    }
    void reset() noexcept { channels = {}; rng = {}; }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c, parameters);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == smooth.previous) return;
        smooth.previous = c; smooth.target = c;
        for (auto i : {dither,jitter,alias,hold,drive,bias,error,glitch,spread,blend}) smooth.target[i] = media::pct(c[i]);
        const auto& model = profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        smooth.target[rate] = static_cast<float>(std::min(sr, static_cast<double>(c[rate]) * model.clockScale));
        smooth.target[alias] = std::min(1.0f, smooth.target[alias] * model.aliasScale);
        smooth.target[hold] *= model.holdScale;
        const float cutoff = std::min(c[tone], model.toneCeiling);
        smooth.target[tone] = cutoff >= 20000 ? 1.0f : media::pole(sr, cutoff);
        smooth.target[compand] = model.companding + 12.0f * media::pct(c[compand]);
        smooth.target[output] = media::gain(c[output]);
        if (immediate) smooth.current = smooth.target;
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; }
    }
    void process(float& left, float& right, bool stereoInput) noexcept
    {
        smooth.tick(); const auto& c = smooth.current;
        const float dryL = left, dryR = right;
        // A two-pole input low-pass reduces folding at the reduced clock rate.
        // Use a bounded rational coefficient, avoiding a per-sample exponential.
        const float w = 2.5132741f * c[rate] / static_cast<float>(sr);
        const float aa = w / (1.0f + w);
        const int nbits = std::clamp(static_cast<int>(std::round(c[bits])),2,24);
        const int levels = 1 << (nbits-1);
        const float inv = 1.0f / static_cast<float>(levels);
        auto& l = channels[0]; auto& r = channels[1];
        const auto clock = [&](Channel& s, float speed) noexcept {
            s.phase += speed;
            if (s.phase >= 1.0f) { s.phase -= 1.0f; return true; }
            return false;
        };
        const float base = c[rate] / static_cast<float>(sr);
        const float common = std::min(1.0f,base * (1.0f + .65f*c[jitter]*rng.bipolar()));
        const bool tickL = clock(l,common);
        const float separate = std::min(1.0f,base*(1.0f+.2f*c[spread]*rng.bipolar()+.65f*c[jitter]*rng.bipolar()));
        const bool tickR = c[spread] > .0001f ? clock(r,media::mix(common,separate,c[spread])) : tickL;
        if (c[spread] <= .0001f) r.phase=l.phase;
        auto render = [&](Channel& s,float input,bool tick) noexcept {
            float x = media::safe(input);
            if(c[drive]>1e-6f) { const float g=1.0f+8.0f*c[drive]; x=media::mix(x,std::tanh(x*g)/std::tanh(g),c[drive]); }
            s.aa1 += aa*(x-s.aa1); s.aa2 += aa*(s.aa1-s.aa2);
            if(tick || !s.started) {
                s.started=true;
                if(s.repeats>0) --s.repeats;
                else {
                    if(c[glitch]>0 && rng.unit()<c[glitch]*.025f) s.repeats=1+static_cast<int>(rng.unit()*c[glitch]*24);
                    float sample = media::mix(s.aa2,x,c[alias]);
                    const float shape = c[compand];
                    // Monotonic rational compressor and its exact inverse. Dither,
                    // bias and bit errors operate in the encoded domain. No logs,
                    // allocations or extra state; original arithmetic at zero.
                    if (shape > 1.0e-6f) {
                        sample = std::clamp(sample, -1.0f, 1.0f);
                        sample = sample * (1.0f + shape) / (1.0f + shape * std::abs(sample));
                    }
                    const float v=std::clamp(sample + (rng.unit()-rng.unit())*c[dither]*inv + .49f*c[bias]*inv,-1.0f,1.0f-inv);
                    int q=std::clamp(static_cast<int>(std::round(v*static_cast<float>(levels))),-levels,levels-1);
                    if(c[error]>0 && rng.unit()<c[error]*.06f) {
                        const unsigned code=static_cast<unsigned>(q+levels) ^ (1u<<std::min(nbits-1,static_cast<int>(rng.unit()*nbits)));
                        q=static_cast<int>(code)-levels;
                    }
                    s.previous=s.held; s.held=static_cast<float>(q)*inv;
                    if (shape > 1.0e-6f)
                        s.held /= 1.0f + shape * (1.0f - std::abs(s.held));
                }
            }
            const float interpolated=media::mix(s.previous,s.held,std::clamp(s.phase,0.0f,1.0f));
            const float reconstructed=media::mix(interpolated,s.held,c[hold]);
            s.colour += c[tone]*(reconstructed-s.colour);
            return media::mix(input,s.colour*c[output],c[blend]);
        };
        left=render(l,dryL,tickL); right=stereoInput?render(r,dryR,tickR):left;
    }
private:
    struct Channel { float phase=0, aa1=0, aa2=0, held=0, previous=0, colour=0; int repeats=0; bool started=false; };
    std::array<Channel,2> channels {}; media::Smooth<count> smooth; media::Random rng; double sr=44100;
};
}
