#pragma once
#include "SimulantMediaCommon.h"
#include "SimulantDynamicsDisplay.h"

namespace simulantfx::dynamics
{
enum Control : std::size_t { threshold, ratio, knee, attack, release, detector, scfreq, link, punch, warmth, ceiling, makeup, output, blend, profile, adapt, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "dynamics_threshold", "THRESH", "Dynamics Threshold", "Set the compression threshold.", -60, 0, 0.1f, -18, "dB" },
    { "dynamics_ratio", "RATIO", "Dynamics Ratio", "Set the compression ratio.", 1, 20, 0.1f, 3, ":1" },
    { "dynamics_knee", "KNEE", "Dynamics Knee", "Set the soft-knee width.", 0, 24, 0.1f, 6, "dB" },
    { "dynamics_attack", "ATTACK", "Dynamics Attack", "Set the compressor attack time.", 0.1f, 150, 0.1f, 10, "ms" },
    { "dynamics_release", "RELEASE", "Dynamics Release", "Set the compressor release time.", 5, 1500, 1, 120, "ms" },
    { "dynamics_detector", "DETECT", "Dynamics Detector", "Blend peak detection toward RMS-like detection.", 0, 100, 1, 50, "%" },
    { "dynamics_scfreq", "SC FREQ", "Dynamics Sidechain Frequency", "Set the detector high-pass cutoff.", 10, 1000, 1, 10, "Hz" },
    { "dynamics_link", "LINK", "Dynamics Stereo Link", "Blend independent detection toward linked stereo compression.", 0, 100, 1, 100, "%" },
    { "dynamics_punch", "PUNCH", "Dynamics Transient Punch", "Enhance or soften attack transients.", -100, 100, 1, 0, "%" },
    { "dynamics_warmth", "WARM", "Dynamics Warmth", "Add soft tape-style saturation after compression.", 0, 100, 1, 0, "%" },
    { "dynamics_ceiling", "CEILING", "Dynamics Ceiling", "Limit instantaneous wet signal peaks to this ceiling.", -18, 6, 0.1f, 6, "dB" },
    { "dynamics_makeup", "MAKEUP", "Dynamics Makeup Gain", "Restore gain after compression before limiting.", -12, 24, 0.1f, 0, "dB" },
    { "dynamics_output", "GAIN", "Dynamics Gain", "Trim the locally processed signal after limiting.", -18, 18, 0.1f, 0, "dB" },
    { "dynamics_blend", "BLEND", "Dynamics Blend", "Mix the local dry and processed signal.", 0, 100, 1, 100, "%" },
    { "dynamics_profile", "PROFILE", "Dynamics Profile", "Select a compressor response character without moving the other controls.", 0, 5, 1, 0, "" },
    { "dynamics_adapt", "ADAPT", "Dynamics Adaptive Release", "Extend recovery after sustained gain reduction while retaining faster recovery from short peaks.", 0, 100, 1, 0, "%" }
}};
inline constexpr std::array<const char*, 6> profileNames {{ "Neutral", "VCA", "Optical", "FET", "Vari-Mu", "Tape" }};
// Creative compressor response approximations, not circuit or hardware models.
// Timing multipliers, ratio excess multiplier, knee multiplier, detector offset, threshold offset.
struct Profile { float attackScale, releaseScale, ratioScale, kneeScale, detectorOffset, thresholdOffset; };
inline constexpr std::array<Profile, 6> profiles {{
    { 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f },
    { .38f, .62f, 1.30f, .45f, -.30f, -1.5f },
    { 1.85f, 2.20f, .72f, 1.75f, .42f, -3.0f },
    { .10f, .38f, 2.05f, .30f, -.48f, -4.0f },
    { 1.40f, 1.65f, .55f, 2.10f, .18f, 1.5f },
    { .65f, .85f, .90f, 2.50f, .28f, -5.0f }
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }

class Engine final
{
public:
    void prepare(double rateHz) noexcept { sr=media::rate(rateHz); smooth.prepare(sr); fastPole=media::timePole(sr,2); slowPole=media::timePole(sr,60); rmsPole=media::timePole(sr,20); adaptPole=media::timePole(sr,180); reset(); setControls(defaults(),true); }
    void reset() noexcept { channels={}; }
    void setControls(Controls c,bool immediate=false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c,parameters); if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c==smooth.previous) return;
        smooth.previous=c; smooth.target=c;
        const auto& model=profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        // Preserve the neutral arithmetic; derive the effective parameters only on change.
        smooth.target[attack]=media::timePole(sr,c[attack]*model.attackScale);
        smooth.target[release]=media::timePole(sr,c[release]*model.releaseScale);
        if(c[profile]>=.5f)
        {
            smooth.target[ratio]=std::clamp(1.0f+(c[ratio]-1.0f)*model.ratioScale,1.0f,30.0f);
            smooth.target[knee]=std::min(36.0f,c[knee]*model.kneeScale);
            smooth.target[threshold]=c[threshold]+model.thresholdOffset;
        }
        smooth.target[scfreq]=c[scfreq]<=10?0.0f:media::pole(sr,c[scfreq]);
        for(auto i:{detector,link,punch,warmth,blend,adapt}) smooth.target[i]=media::pct(c[i]);
        smooth.target[detector]=std::clamp(smooth.target[detector]+model.detectorOffset,0.0f,1.0f);
        for(auto i:{ceiling,makeup,output}) smooth.target[i]=media::gain(c[i]);
        if(immediate) smooth.current=smooth.target;
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; }
    }
    void process(float& left,float& right,bool stereoInput, MeterSample* meter=nullptr, bool externalDetector=false, float sideLeft=0.0f, float sideRight=0.0f) noexcept
    {
        smooth.tick(); const auto& c=smooth.current; const float dryL=left,dryR=right;
        if (meter) { meter->gain=1.0f; meter->ceiling=c[ceiling]; }
        auto sense=[&](Channel& s,float x) noexcept {
            x=media::safe(x); s.hp+=c[scfreq]*(x-s.hp); if(c[scfreq]>0) x-=s.hp; else s.hp=0;
            const float level=std::abs(x); s.rms+=rmsPole*(level*level-s.rms);
            s.fast+=fastPole*(level-s.fast); s.slow+=slowPole*(level-s.slow);
            return media::mix(level,std::sqrt(std::max(0.0f,s.rms)),c[detector]);
        };
        const float dl=sense(channels[0],externalDetector?sideLeft:left), dr=stereoInput?sense(channels[1],externalDetector?sideRight:right):dl;
        const float linked=std::max(dl,dr);
        auto render=[&](Channel& s,float input,float level) noexcept {
            level=media::mix(level,linked,c[link]);
            const float over=20.0f*std::log10(std::max(1e-9f,level))-c[threshold];
            const float slope=1.0f-1.0f/std::max(1.0f,c[ratio]);
            const float k=c[knee]; float reduction=0;
            if(k>1e-5f && over>-.5f*k && over<.5f*k) { const float t=over+.5f*k; reduction=slope*t*t/(2.0f*k); }
            else if(over>0) reduction=slope*over;
            float recovery=c[release];
            if(c[adapt]>1e-6f)
            {
                // A slowly averaged reduction history distinguishes short peaks from sustained compression.
                s.history+=adaptPole*(std::clamp(s.reduction*(1.0f/12.0f),0.0f,1.0f)-s.history);
                recovery/=1.0f+3.0f*c[adapt]*s.history;
            }
            else s.history=0.0f;
            s.reduction+=(reduction>s.reduction?c[attack]:recovery)*(reduction-s.reduction);
            const float transient=std::clamp((s.fast-s.slow)/(s.slow+.025f),0.0f,1.0f);
            const float compressorGain=media::gain(-s.reduction);
            float x=media::safe(input)*compressorGain*(1.0f+.65f*c[punch]*transient)*c[makeup];
            if(c[warmth]>1e-6f) { const float g=1.0f+3.0f*c[warmth]; x=media::mix(x,std::tanh(x*g)/std::tanh(g),c[warmth]); }
            if (meter)
            {
                const float magnitude=std::abs(x);
                const float limiterGain=magnitude>c[ceiling] ? c[ceiling]/magnitude : 1.0f;
                meter->gain=std::min(meter->gain, compressorGain*limiterGain);
            }
            x=std::clamp(x,-c[ceiling],c[ceiling]);
            return media::mix(input,x*c[output],c[blend]);
        };
        left=render(channels[0],dryL,dl); right=stereoInput?render(channels[1],dryR,dr):left;
    }
private:
    struct Channel { float hp=0,rms=0,fast=0,slow=0,reduction=0,history=0; };
    std::array<Channel,2> channels {}; media::Smooth<count> smooth; double sr=44100; float fastPole=0,slowPole=0,rmsPole=0,adaptPole=0;
};
}
