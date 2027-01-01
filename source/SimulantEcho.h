#pragma once
#include "SimulantMediaCommon.h"
#include "SimulantDelayLine.h"
namespace simulantfx::echo
{
enum Control : std::size_t { time, heads, spacing, feedback, drive, wow, flutter, age, lowcut, highcut, cross, width, output, blend, profile, smear, sync, division, count };
inline constexpr std::array<media::Parameter,count> parameters {{
    {"echo_time","TIME","Echo Time","Set the longest playback head delay; short times give comb and flange-like effects.",1,1000,0.1f,300,"ms"},
    {"echo_heads","HEADS","Echo Heads","Choose one, two or three playback heads.",1,3,1,1,""},
    {"echo_spacing","SPACING","Echo Head Spacing","Set the spacing of additional playback heads.",10,100,1,80,"%"},
    {"echo_feedback","FEEDBACK","Echo Feedback","Return the longest playback head to the recording path; maximum gives a very long, bounded repeat.",0,100,1,50,"%"},
    {"echo_drive","DRIVE","Echo Drive","Drive the recording into strong saturation and soften the feedback path.",0,100,1,0,"%"},
    {"echo_wow","WOW","Echo Wow","Add slow delay-time instability, up to deep pitch bending.",0,100,1,0,"%"},
    {"echo_flutter","FLUTTER","Echo Flutter","Add rapid delay-time instability, up to extreme flutter.",0,100,1,0,"%"},
    {"echo_age","AGE","Echo Age","Darken playback heads and intensify nonlinear wear on regenerated repeats.",0,100,1,10,"%"},
    {"echo_lowcut","LO CUT","Echo Low Cut","Remove low frequencies from all playback heads and the feedback path.",10,2500,1,30,"Hz"},
    {"echo_highcut","HI CUT","Echo High Cut","Limit the bandwidth of playback heads.",200,20000,10,16000,"Hz"},
    {"echo_cross","CROSS","Echo Cross Feedback","Cross the stereo feedback paths for alternating repeats.",0,100,1,0,"%"},
    {"echo_width","WIDTH","Echo Width","Adjust echo stereo separation.",0,200,1,100,"%"},
    {"echo_output","GAIN", "Echo Gain","Trim the locally processed signal.",-18,18,0.1f,0,"dB"},
    {"echo_blend","BLEND","Echo Blend","Mix the input and echo signal.",0,100,1,70,"%"},
    {"echo_profile","PROFILE","Echo Profile","Choose a playback-head and regeneration character.",0,5,1,0,""},
    {"echo_smear","SMEAR","Echo Smear","Blur each repeat from clear playback to soft, smeared echoes.",0,100,1,0,"%"},
    {"echo_sync","SYNC","Echo Sync","Use host-tempo note divisions instead of free milliseconds.",0,1,1,0,""},
    {"echo_division","DIVISION","Echo Division","Set the longest playback head delay as a musical note division, bounded to four seconds.",0,8,1,5,""}
}};
inline constexpr std::array<const char*,6> profileNames {"Neutral","Tape","Studio","BBD","Oil Can","Digital"};
struct Profile { float highcut, lowcut, drive, age, feedback, wow, flutter, smear, width; };
inline constexpr std::array<Profile,6> profiles {{
    {1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,1.0f,0.0f,1.0f},
    {0.82f,1.05f,1.10f,1.20f,0.98f,1.08f,1.10f,0.18f,0.95f},
    {1.18f,0.92f,0.88f,0.75f,1.02f,0.82f,0.88f,0.05f,1.05f},
    {0.55f,1.10f,1.22f,1.10f,0.88f,1.04f,1.22f,0.28f,0.92f},
    {0.72f,1.08f,1.05f,0.95f,0.96f,1.28f,1.35f,0.34f,0.90f},
    {1.28f,0.95f,0.78f,0.60f,1.04f,0.70f,0.72f,0.02f,1.10f}
}};
inline constexpr std::array<const char*,9> divisionNames {{ "1/16", "1/8T", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1/1" }};
inline constexpr std::array<double,9> divisionBeats {{ .25, 1.0/3.0, .5, 2.0/3.0, .75, 1.0, 1.5, 2.0, 4.0 }};
inline float syncedTimeMs(float choice, double bpm) noexcept
{
    const auto i=static_cast<std::size_t>(std::lround(std::clamp(std::isfinite(choice)?choice:5.0f,0.0f,8.0f)));
    bpm=std::isfinite(bpm)&&bpm>0.0?std::clamp(bpm,10.0,1000.0):120.0;
    return static_cast<float>(std::clamp(60000.0*divisionBeats[i]/bpm,1.0,4000.0));
}
using Controls=std::array<float,count>;
inline Controls defaults() noexcept {return media::defaults(parameters);}
class Engine final
{
public:
    void prepare(double rateHz) {
        sr=media::rate(rateHz); smooth.prepare(sr);
        for(auto& d:delay) d.prepare(static_cast<std::size_t>(sr*4.03)+8);
        reset(); setControls(defaults(),true);
    }
    void reset() noexcept {for(auto& d:delay)d.reset(); hp={};lp={}; wetLP={}; wetHP={}; smearLP={}; wowPhase=flutterPhase=0;}
    void setControls(Controls c,bool immediate=false,double bpm=120.0, const std::array<bool,count>& hard = {}) noexcept {
        media::sanitise(c,parameters);
        const float effectiveTime=(c[sync]>=.5f?syncedTimeMs(c[division],bpm):c[time])*.001f*static_cast<float>(sr);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c==smooth.previous && effectiveTime==smooth.target[time]) return;
        smooth.previous=c; smooth.target=c;
        const auto& p=profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        smooth.target[time]=effectiveTime;
        for(auto i:{spacing,feedback,drive,wow,flutter,age,cross,width,blend,smear}) smooth.target[i]=media::pct(c[i]);
        smooth.target[feedback]=std::min(1.0f, smooth.target[feedback] * p.feedback);
        smooth.target[drive]=std::min(1.0f, smooth.target[drive] * p.drive);
        smooth.target[wow]=std::min(1.0f, smooth.target[wow] * p.wow);
        smooth.target[flutter]=std::min(1.0f, smooth.target[flutter] * p.flutter);
        smooth.target[age]=std::min(1.0f, smooth.target[age] * p.age);
        smooth.target[smear]=std::min(1.0f, smooth.target[smear] + p.smear);
        smooth.target[width]=std::min(2.0f, smooth.target[width] * p.width);
        smooth.target[lowcut]=media::pole(sr,std::clamp(c[lowcut]*p.lowcut,10.0f,2500.0f));
        smooth.target[highcut]=media::pole(sr,std::clamp(c[highcut]*p.highcut,200.0f,20000.0f));
        smooth.target[output]=media::gain(c[output]); if(immediate)smooth.current=smooth.target;
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; if(hard[time]||hard[sync]||hard[division]) smooth.current[time]=smooth.target[time]; }
    }
    void process(float& left,float& right,bool stereoInput) noexcept {
        smooth.tick(); const auto& c=smooth.current; const float dryL=left,dryR=right;
        std::array<float,2> tap{},wet{};
        media::advance(wowPhase,.37,sr); media::advance(flutterPhase,6.5,sr);
        for(std::size_t i=0;i<2;++i) {
            const float nominalSeconds=c[time]/static_cast<float>(sr);
            const float instability=static_cast<float>(sr)*(
                std::min(.024f,nominalSeconds*.65f)*c[wow]*c[wow]*media::sine(wowPhase+.08*static_cast<double>(i))
                +std::min(.005f,nominalSeconds*.30f)*c[flutter]*c[flutter]*media::sine(flutterPhase+.19*static_cast<double>(i)));
            const float t=std::max(1.0f,c[time]+instability);
            tap[i]=delay[i].read(t);
            const float w2=std::clamp(c[heads]-1.0f,0.0f,1.0f),w3=std::clamp(c[heads]-2.0f,0.0f,1.0f);
            const float extra2=w2>0.00001f?w2*delay[i].read(t*(1.0f-.32f*c[spacing])):0.0f;
            const float extra3=w3>0.00001f?w3*delay[i].read(t*(1.0f-.64f*c[spacing])):0.0f;
            const float multi=(tap[i]+extra2+extra3)/(1.0f+.25f*(w2+w3));
            wetHP[i]+=c[lowcut]*(multi-wetHP[i]);
            wetLP[i]+=c[highcut]*(1.0f-.85f*c[age])*(multi-wetHP[i]-wetLP[i]); wet[i]=wetLP[i];
            hp[i]+=c[lowcut]*(tap[i]-hp[i]);
            lp[i]+=c[highcut]*(1.0f-.97f*c[age])*(tap[i]-hp[i]-lp[i]);
        }
        for(std::size_t i=0;i<2;++i) {
            const float input=media::safe(i==0?left:(stereoInput?right:left));
            const float driveGain=1.0f+15.0f*c[drive]*c[drive];
            const float driven=input*driveGain;
            const float recorded=media::mix(input,driven/(1.0f+std::abs(driven)),c[drive]);
            // No gain greater than unity in the feedback loop; maximum is
            // deliberately near runaway but remains bounded and decays.
            const float returned=.97f*c[feedback]*media::mix(lp[i],lp[1-i],stereoInput?c[cross]:0.0f);
            const float softness=1.6f*c[drive]+1.4f*c[age];
            const float repeat=returned/(1.0f+softness*std::abs(returned));
            delay[i].push(media::safe(recorded+repeat));
            const float smearCoeff=0.02f + 0.28f*c[smear]*c[smear];
            smearLP[i] += smearCoeff * (wet[i] - smearLP[i]);
            wet[i] = media::mix(wet[i], smearLP[i], c[smear]);
        }
        const float m=.5f*(wet[0]+wet[1]),s=.5f*(wet[0]-wet[1])*c[width];
        left=media::mix(dryL,(stereoInput?m+s:m)*c[output],c[blend]);
        right=stereoInput?media::mix(dryR,(m-s)*c[output],c[blend]):left;
    }
private:
    std::array<media::DelayLine,2> delay; std::array<float,2> hp{},lp{},wetLP{},wetHP{},smearLP{};
    media::Smooth<count> smooth; double sr=44100,wowPhase=0,flutterPhase=0;
};
}
