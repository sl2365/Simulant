#pragma once
#include "SimulantMediaCommon.h"

namespace simulantfx::tone
{
enum Control : std::size_t { lowcut, highcut, bassfreq, bass, midfreq, mid, midwidth, treblefreq, treble, presence, drive, width, output, blend, profile, tilt, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "tone_lowcut", "LOW CUT", "Tone Low Cut", "Set the high-pass cutoff frequency.", 10, 1500, 1, 10, "Hz" },
    { "tone_highcut", "HIGH CUT", "Tone High Cut", "Set the low-pass cutoff frequency.", 500, 20000, 10, 20000, "Hz" },
    { "tone_bassfreq", "B FREQ", "Tone Bass Frequency", "Set the bass shelf transition frequency.", 40, 1000, 1, 150, "Hz" },
    { "tone_bass", "BASS", "Tone Bass Gain", "Boost or cut low frequencies.", -18, 18, 0.1f, 0, "dB" },
    { "tone_midfreq", "M FREQ", "Tone Mid Frequency", "Set the centre of the midrange band.", 150, 8000, 10, 1000, "Hz" },
    { "tone_mid", "MID", "Tone Mid Gain", "Boost or cut the midrange band.", -18, 18, 0.1f, 0, "dB" },
    { "tone_midwidth", "M WIDTH", "Tone Mid Width", "Set the midrange bandwidth in octaves.", 0.5f, 4, 0.1f, 2, "oct" },
    { "tone_treblefreq", "T FREQ", "Tone Treble Frequency", "Set the treble shelf transition frequency.", 1000, 14000, 10, 4000, "Hz" },
    { "tone_treble", "TREBLE", "Tone Treble Gain", "Boost or cut high frequencies.", -18, 18, 0.1f, 0, "dB" },
    { "tone_presence", "PRESENCE", "Tone Presence", "Boost or cut the upper-mid presence band.", -12, 12, 0.1f, 0, "dB" },
    { "tone_drive", "DRIVE", "Tone Speaker Drive", "Apply soft speaker-style saturation.", 0, 100, 1, 0, "%" },
    { "tone_width", "WIDTH", "Tone Stereo Width", "Adjust the stereo side level.", 0, 200, 1, 100, "%" },
    { "tone_output", "GAIN", "Tone Gain", "Trim the locally processed signal.", -18, 18, 0.1f, 0, "dB" },
    { "tone_blend", "BLEND", "Tone Blend", "Mix the local dry and processed signal.", 0, 100, 1, 100, "%" },
    { "tone_profile", "PROFILE", "Tone Profile", "Select an independent media or speaker frequency response.", 0, 5, 1, 0, "" },
    { "tone_tilt", "TILT", "Tone Tilt", "Tilt the spectrum around 1 kHz from dark to bright; zero is neutral.", -12, 12, .1f, 0, "dB" }
}};
inline constexpr std::array<const char*, 6> profileNames {{ "Neutral", "Speaker", "Radio", "Cassette", "Telephone", "Horn" }};
// Original audio-domain response approximations, not measured cabinets or equalisation standards.
// Two cascaded high/low pass stages, broad midrange emphasis, and modest level compensation.
struct Profile { float lowHz, highHz, midLowHz, midHighHz, emphasis, gain; };
inline constexpr std::array<Profile, 6> profiles {{
    { 65, 9000, 300, 2200, .30f, 1.12f }, // neutral uses zero wet mix
    { 95, 4800, 450, 2300, .65f, 1.25f },
    { 220, 3200, 550, 1800, .90f, 1.30f },
    { 45, 11500, 180, 900, .22f, 1.08f },
    { 380, 2400, 800, 1900, .85f, 1.40f },
    { 650, 6800, 1200, 3300, 1.05f, 1.30f }
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }

class Engine final
{
public:
    void prepare(double rateHz) noexcept { sr=media::rate(rateHz); smooth.prepare(sr); presenceLow=media::pole(sr,1800); presenceHigh=media::pole(sr,5000); tiltPole=media::pole(sr,1000); reset(); setControls(defaults(),true); }
    void reset() noexcept { channels={}; }
    void setControls(Controls c,bool immediate=false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c,parameters); if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c==smooth.previous) return;
        smooth.previous=c; smooth.target=c;
        smooth.target[lowcut]=c[lowcut]<=10?0.0f:media::pole(sr,c[lowcut]);
        smooth.target[highcut]=c[highcut]>=20000?1.0f:media::pole(sr,c[highcut]);
        smooth.target[bassfreq]=media::pole(sr,c[bassfreq]); smooth.target[treblefreq]=media::pole(sr,c[treblefreq]);
        const float half=std::pow(2.0f,c[midwidth]*.5f);
        smooth.target[midfreq]=media::pole(sr,c[midfreq]/half);
        smooth.target[midwidth]=media::pole(sr,c[midfreq]*half);
        for(auto i:{bass,mid,treble,presence}) smooth.target[i]=media::gain(c[i])-1.0f;
        smooth.target[output]=media::gain(c[output]);
        for(auto i:{drive,width,blend}) smooth.target[i]=media::pct(c[i]);
        const int choice=std::clamp(static_cast<int>(std::lround(c[profile])),0,5);
        if(immediate || choice!=shapeIndex)
        {
            shapeIndex=choice;
            const auto& model=profiles[static_cast<std::size_t>(choice)];
            shapeTarget={media::pole(sr,model.lowHz),media::pole(sr,model.highHz),
                media::pole(sr,model.midLowHz),media::pole(sr,model.midHighHz),model.emphasis,model.gain};
        }
        smooth.target[profile]=choice!=0 ? 1.0f : 0.0f;
        smooth.target[tilt]=media::gain(c[tilt]*.5f);
        if(immediate) { smooth.current=smooth.target; shapeCurrent=shapeTarget; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; if(hard[midfreq]||hard[midwidth]) { smooth.current[midfreq]=smooth.target[midfreq]; smooth.current[midwidth]=smooth.target[midwidth]; } }
    }
    void process(float& left,float& right,bool stereoInput) noexcept
    {
        smooth.tick();
        // Snap only the inaudible tilt tail to exact unity (float smoothing can stall near 1).
        if(smooth.target[tilt]==1.0f && std::abs(smooth.current[tilt]-1.0f)<.0005f)
            smooth.current[tilt]=1.0f;
        const auto& c=smooth.current; const float dryL=left,dryR=right;
        const bool shapeActive=c[profile]>1e-6f;
        const bool tiltActive=std::abs(c[tilt]-1.0f)>1e-6f;
        if(shapeActive)
            for(std::size_t i=0;i<shapeCurrent.size();++i)
                shapeCurrent[i]+=smooth.coefficient*(shapeTarget[i]-shapeCurrent[i]);
        else if(shapeCurrent!=shapeTarget) shapeCurrent=shapeTarget;
        const float lowGain=tiltActive ? 1.0f/c[tilt] : 1.0f;
        auto render=[&](Channel& s,float input) noexcept {
            float x=media::safe(input);
            s.hp+=c[lowcut]*(x-s.hp); if(c[lowcut]>0) x-=s.hp; else s.hp=0;
            s.lp+=c[highcut]*(x-s.lp); x=s.lp;
            s.b+=c[bassfreq]*(x-s.b); s.t+=c[treblefreq]*(x-s.t);
            s.ml+=c[midfreq]*(x-s.ml); s.mh+=c[midwidth]*(x-s.mh);
            s.pl+=presenceLow*(x-s.pl); s.ph+=presenceHigh*(x-s.ph);
            x+=c[bass]*s.b+c[mid]*(s.mh-s.ml)+c[treble]*(x-s.t)+c[presence]*(s.ph-s.pl);
            if(c[drive]>1e-6f) { const float g=1.0f+5.0f*c[drive]; x=media::mix(x,std::tanh(x*g)/std::tanh(g),c[drive]); }
            if(shapeActive)
            {
                const auto& a=shapeCurrent;
                float y=x;
                s.modelHp1+=a[0]*(y-s.modelHp1); y-=s.modelHp1;
                s.modelHp2+=a[0]*(y-s.modelHp2); y-=s.modelHp2;
                s.modelLp1+=a[1]*(y-s.modelLp1);
                s.modelLp2+=a[1]*(s.modelLp1-s.modelLp2); y=s.modelLp2;
                s.modelMidLow+=a[2]*(y-s.modelMidLow);
                s.modelMidHigh+=a[3]*(y-s.modelMidHigh);
                y=(y+a[4]*(s.modelMidHigh-s.modelMidLow))*a[5];
                x=media::mix(x,y,c[profile]);
            }
            else s.modelHp1=s.modelHp2=s.modelLp1=s.modelLp2=s.modelMidLow=s.modelMidHigh=0.0f;
            if(tiltActive)
            {
                s.tiltLow+=tiltPole*(x-s.tiltLow);
                x=lowGain*s.tiltLow+c[tilt]*(x-s.tiltLow);
            }
            else s.tiltLow=0.0f;
            return x;
        };
        float l=render(channels[0],left), r=stereoInput?render(channels[1],right):l;
        if(stereoInput) { const float m=.5f*(l+r), s=.5f*(l-r)*c[width]; l=m+s; r=m-s; }
        left=media::mix(dryL,l*c[output],c[blend]); right=stereoInput?media::mix(dryR,r*c[output],c[blend]):left;
    }
private:
    struct Channel {
        float hp=0,lp=0,b=0,t=0,ml=0,mh=0,pl=0,ph=0;
        float modelHp1=0,modelHp2=0,modelLp1=0,modelLp2=0,modelMidLow=0,modelMidHigh=0,tiltLow=0;
    };
    std::array<Channel,2> channels {};
    media::Smooth<count> smooth;
    std::array<float,6> shapeCurrent {},shapeTarget {};
    int shapeIndex=-1;
    double sr=44100;
    float presenceLow=0,presenceHigh=0,tiltPole=0;
};
}
