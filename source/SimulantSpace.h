#pragma once
#include "SimulantMediaCommon.h"
#include "SimulantDelayLine.h"
namespace simulantfx::space
{
enum Control : std::size_t { predelay, size, decay, diffusion, damp, lowcut, highcut, modulation, rate, spring, grain, width, output, blend, profile, early, count };
inline constexpr std::array<media::Parameter,count> parameters {{
    {"space_predelay","PRE","Space Predelay","Delay the reverb onset.",0,200,1,10,"ms"},
    {"space_size","SIZE","Space Size","Scale the virtual reflection paths.",15,300,1,100,"%"},
    {"space_decay","DECAY","Space Decay","Set the approximate reverberation decay time.",0.1f,24,0.1f,3.5f,"s"},
    {"space_diffusion","DIFFUSE","Space Diffusion","Mix feedback between reflection paths for a denser tail.",0,100,1,85,"%"},
    {"space_damp","DAMP","Space Damping","Absorb high frequencies within the feedback network.",0,100,1,30,"%"},
    {"space_lowcut","LO CUT","Space Low Cut","Remove low frequencies from the wet input.",10,2500,1,40,"Hz"},
    {"space_highcut","HI CUT","Space High Cut","Limit the wet output bandwidth.",200,20000,10,15000,"Hz"},
    {"space_mod","MOD","Space Modulation","Sweep reflection delays from subtle movement to deep pitch warble.",0,100,1,10,"%"},
    {"space_rate","M RATE","Space Modulation Rate","Set reflection modulation frequency.",0.1f,12,0.1f,0.5f,"Hz"},
    {"space_spring","SPRING","Space Spring","Blend resonant, dispersive spring-like reflections with the main reverb.",0,100,1,0,"%"},
    {"space_grain","GRAIN","Space Grain","Degrade the wet tail from clean to coarse, low-rate quantisation.",0,100,1,0,"%"},
    {"space_width","WIDTH","Space Width","Adjust reverberation stereo separation.",0,200,1,100,"%"},
    {"space_output","GAIN", "Space Gain","Trim the locally processed signal.",-18,18,0.1f,0,"dB"},
    {"space_blend","BLEND","Space Blend","Mix the dry signal and reverberation.",0,100,1,70,"%"},
    {"space_profile","PROFILE","Space Profile","Choose a reflection and decay character.",0,5,1,0,""},
    {"space_early","EARLY","Space Early Reflections","Blend short stereo reflections with the reverberant tail.",0,100,1,0,"%"}
}};
inline constexpr std::array<const char*,6> profileNames {"Neutral","Room","Hall","Plate","Spring","Digital"};
// Creative response profiles, not measured room impulse responses.
struct Profile { float size, decay, dampingHz, diffusion, spring, grain, width; };
inline constexpr std::array<Profile,6> profiles {{
    {1.0f,1.0f,1.0f,1.0f,0.0f,0.0f,1.0f},
    {.48f,.38f,.68f,.78f,0.0f,0.0f,.85f},
    {1.75f,1.60f,.72f,1.12f,0.0f,0.0f,1.35f},
    {.82f,1.22f,1.75f,1.18f,0.0f,0.0f,1.18f},
    {.64f,.68f,.78f,.62f,.72f,0.0f,.70f},
    {1.18f,.82f,.48f,.90f,0.0f,.52f,1.25f}
}};
using Controls=std::array<float,count>;
inline Controls defaults() noexcept {return media::defaults(parameters);}
class Engine final
{
public:
    void prepare(double rateHz) {
        sr=media::rate(rateHz); smooth.prepare(sr);
        springTone=media::pole(sr,5500.0f); springHighpass=media::pole(sr,220.0f);
        for(auto& d:pre) d.prepare(static_cast<std::size_t>(sr*.201)+8);
        for(auto& d:earlyLines) d.prepare(static_cast<std::size_t>(sr*.085)+8);
        for(auto& d:lines) d.prepare(static_cast<std::size_t>(sr*.20)+8);
        for(auto& d:dispersion) d.prepare(static_cast<std::size_t>(sr*.020)+8);
        for(auto& d:springDelay) d.prepare(static_cast<std::size_t>(sr*.040)+8);
        reset(); setControls(defaults(),true);
    }
    void reset() noexcept {
        for(auto& d:pre) d.reset();
        for(auto& d:earlyLines) d.reset();
        for(auto& d:lines) d.reset();
        for(auto& d:dispersion) d.reset();
        for(auto& d:springDelay) d.reset();
        damped={}; hp={}; lp={}; held={}; springLP={}; springDC={}; phase=0; grainPhase=1;
    }
    void setControls(Controls c,bool immediate=false, const std::array<bool,count>& hard = {}) noexcept {
        media::sanitise(c,parameters); if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c==smooth.previous) return;
        smooth.previous=c; smooth.target=c;
        const auto& p=profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        smooth.target[predelay]=c[predelay]*.001f*static_cast<float>(sr);
        smooth.target[size]=p.size==1.0f ? media::pct(c[size])
            : std::clamp(media::pct(c[size])*p.size,.15f,3.0f);
        smooth.target[decay]=1.0f/c[decay]/p.decay;
        for(std::size_t i=0;i<4;++i)
            feedbackTarget[i]=std::exp(-6.907755f*seconds[i]*smooth.target[size]*smooth.target[decay]);
        smooth.target[diffusion]=std::min(1.0f,media::pct(c[diffusion])*p.diffusion);
        smooth.target[damp]=media::pole(sr,18000.0f*std::pow(0.01f,media::pct(c[damp]))*p.dampingHz);
        smooth.target[lowcut]=media::pole(sr,c[lowcut]); smooth.target[highcut]=media::pole(sr,c[highcut]);
        for(auto i:{modulation,spring,grain,width,blend,early}) smooth.target[i]=media::pct(c[i]);
        smooth.target[spring]=media::mix(smooth.target[spring],1.0f,p.spring);
        smooth.target[grain]=media::mix(smooth.target[grain],1.0f,p.grain);
        smooth.target[width]=std::min(2.0f,smooth.target[width]*p.width);
        smooth.target[output]=media::gain(c[output]);
        if(immediate) { smooth.current=smooth.target; feedbackCurrent=feedbackTarget; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; if(hard[size]||hard[decay]) feedbackCurrent=feedbackTarget; }
    }
    void process(float& left,float& right,bool stereoInput) noexcept {
        smooth.tick(); const auto& c=smooth.current; const float dryL=left,dryR=right;
        std::array<float,2> input {media::safe(left), media::safe(stereoInput?right:left)};
        std::array<float,2> earlyWet{};
        for(std::size_t i=0;i<2;++i) {
            hp[i]+=c[lowcut]*(input[i]-hp[i]); float x=input[i]-hp[i];
            const float delayed=pre[i].read(std::max(1.0f,c[predelay])); pre[i].push(x);
            input[i]=media::mix(x,delayed,std::min(1.0f,c[predelay]));
            // Short asymmetric stereo taps follow PRE but precede input diffusion.
            // Keep history primed while active; skip tap reads when EARLY is zero.
            if(c[early]>0.0f) {
                const float scale=static_cast<float>(sr)*c[size];
                earlyWet[i]=.48f*earlyLines[i].read(scale*(i==0?.0061f:.0083f))
                    +.30f*earlyLines[i].read(scale*(i==0?.0137f:.0119f))
                    -.18f*earlyLines[i].read(scale*(i==0?.0211f:.0247f));
            }
            earlyLines[i].push(input[i]);
            // Two short all-pass stages densify the input before the FDN.
            for(std::size_t stage=0;stage<2;++stage) {
                const auto k=i*2+stage;
                const float ap=dispersion[k].read(static_cast<float>(sr)*diffuserSeconds[k]);
                const float y=ap-.65f*input[i]; dispersion[k].push(input[i]+.65f*y);
                input[i]=media::mix(input[i],y,c[diffusion]);
            }
        }
        std::array<float,4> taps{}; float sum=0;
        media::advance(phase,c[rate],sr);
        for(std::size_t i=0;i<4;++i) {
            const float t=seconds[i]*c[size];
            taps[i]=lines[i].read(static_cast<float>(sr)*(t+std::min(.012f,t*.65f)*c[modulation]*c[modulation]*media::sine(phase+.25*static_cast<double>(i))));
            damped[i]+=c[damp]*(taps[i]-damped[i]); sum+=damped[i];
        }
        // Orthogonal Householder feedback, continuously mixed with identity.
        for(std::size_t i=0;i<4;++i) {
            feedbackCurrent[i]+=smooth.coefficient*(feedbackTarget[i]-feedbackCurrent[i]);
            const float feedback=feedbackCurrent[i];
            const float scattered=damped[i]-.5f*sum;
            lines[i].push(media::safe(.70f*input[i%2]*(i<2?1.0f:-1.0f)+feedback*media::mix(damped[i],scattered,c[diffusion])));
        }
        std::array<float,2> wet{.5f*(taps[0]+taps[1]-taps[2]+taps[3]),.5f*(taps[0]-taps[1]+taps[2]+taps[3])};
        // Parallel resonant spring-like path. Feedback stays below unity.
        // A fixed pair of differently tuned paths creates an audible metallic ring.
        for(std::size_t i=0;i<2;++i) {
            const float r=springDelay[i].read(static_cast<float>(sr)*(i==0?.0233f:.0317f));
            springLP[i]+=springTone*(r-springLP[i]);
            springDC[i]+=springHighpass*(springLP[i]-springDC[i]);
            const float ring=springLP[i]-springDC[i];
            springDelay[i].push(media::safe(.6f*input[i]+.3f*wet[i]+.86f*ring));
            wet[i]=media::mix(wet[i], .55f*wet[i]+1.8f*ring, c[spring]);
        }
        if(c[early]>0.0f) {
            // Cross-mix both reflection sets, with a bounded tail-to-early balance.
            const float balance=.85f*c[early];
            for(std::size_t i=0;i<2;++i)
                wet[i]=media::mix(wet[i],.75f*earlyWet[i]+.25f*earlyWet[1-i],balance);
        }
        const float coarse=c[grain]*c[grain];
        grainPhase+=1.0f/(1.0f+(std::max(1.0f,static_cast<float>(sr)/450.0f)-1.0f)*coarse);
        if(grainPhase>=1.0) {
            grainPhase-=std::floor(grainPhase);
            const float levels=256.0f/(1.0f+31.0f*coarse);
            for(std::size_t i=0;i<2;++i) held[i]=std::round(wet[i]*levels)/levels;
        }
        for(std::size_t i=0;i<2;++i) { wet[i]=media::mix(wet[i],held[i],c[grain]); lp[i]+=c[highcut]*(wet[i]-lp[i]); wet[i]=lp[i]; }
        const float m=.8f*(wet[0]+wet[1]), s=.8f*(wet[0]-wet[1])*c[width];
        left=media::mix(dryL,(stereoInput?m+s:m)*c[output],c[blend]);
        right=stereoInput?media::mix(dryR,(m-s)*c[output],c[blend]):left;
    }
private:
    std::array<media::DelayLine,2> pre,springDelay,earlyLines; std::array<media::DelayLine,4> lines,dispersion;
    inline static constexpr std::array<float,4> diffuserSeconds {.0047f,.0123f,.0061f,.0171f};
    inline static constexpr std::array<float,4> seconds {.0297f,.0371f,.0437f,.0539f};
    std::array<float,4> damped{},feedbackCurrent{},feedbackTarget{}; std::array<float,2> hp{},lp{},held{},springLP{},springDC{};
    float springTone=0,springHighpass=0;
    media::Smooth<count> smooth; double sr=44100,phase=0,grainPhase=1;
};
}
