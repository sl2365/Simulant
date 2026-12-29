#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "SimulantTransportCurves.h"
#include "SimulantTransportTiming.h"

// Independent variable-speed and rhythmic slice renderer. The ordinary timed
// Classic transport path remains separate. Nothing allocates while processing.
namespace simulantfx::stopPerformance
{
enum Mode { classic, loop, modern };
// Preserve all fourteen existing stored choice indices.
inline constexpr std::array<double, 25> divisions { .0625, .125, 1.0/6.0, .25, 1.0/3.0, .5, 2.0/3.0, 1.0, 4.0/3.0, 2.0, 4.0, 8.0, 16.0, 32.0,
    1.0/12.0, 1.0/24.0, .03125, 6.0, 3.0, 1.5, .75, .375, .1875, .09375, .046875 };
inline constexpr std::array<const char*, divisions.size()> names { "1/64", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T", "1/2", "1 BAR", "2 BAR", "4 BAR", "8 BAR",
    "1/32T", "1/64T", "1/128", "1/1D", "1/2D", "1/4D", "1/8D", "1/16D", "1/32D", "1/64D", "1/128D" };
inline constexpr auto sliceOrder=transportTiming::durationOrder(divisions,true);
// 32 quarter notes at the minimum supported tempo (20 BPM).
inline constexpr double maxSliceHistorySeconds = 32.0 * 60.0 / 20.0;
inline constexpr double classicHistorySeconds = 30.0;

class Engine
{
public:
    void prepare(double sr)
    {
        sampleRate=std::isfinite(sr)&&sr>0.0?sr:48000.0;
        history.assign(static_cast<std::size_t>(std::ceil(sampleRate*maxSliceHistorySeconds))+2, {});
        cursor=valid=0;
        // At most 5 ms; shorter slices can still retrigger without timer pumping.
        fadeSamples=std::max(1,static_cast<int>(sampleRate*.005));
        speedGainSmoothing=1.0f-std::exp(-1.0f/static_cast<float>(sampleRate*.005));
        reset();
    }

    void reset() noexcept
    {
        running=false; frozen=false; mode=classic; mix=0; lag=phase=0;
        length=0; anchor=0; lastCell=0; fadeRemaining=0; last={}; from={};
        currentSpeed=achievedSpeed=1.0; nextMaxLag=0.0; gain=speedGain=1.0f;
    }

    void record(float left,float right) noexcept
    {
        if (frozen || history.empty()) return;
        history[cursor]={left,right};
        cursor=(cursor+1)%history.size();
        valid=std::min(valid+1,history.size());
    }

    bool active() const noexcept { return running || mix>0.0f; }
    float blend() const noexcept { return mix; }
    float effectiveSpeed() const noexcept { return static_cast<float>(achievedSpeed); }

    // Called after writing the current input to the ordinary tape history.
    // 'cell' advances at selected PPQ divisions (or the free fallback clock).
    void begin(int newMode,bool requested,float speed,int sliceSamples,
               std::int64_t cell,bool freeLoop,int tapeValid,int tapeCapacity) noexcept
    {
        if (!requested && !active()) return;
        currentSpeed=std::clamp(static_cast<double>(std::isfinite(speed)?speed:1.0f),-1.0,2.0);
        if (requested && (!running || newMode!=mode))
        {
            const bool switching=active();
            mode=newMode; running=true; frozen=false; lag=phase=0; length=0;
            lastCell=cell;
            if (switching) startFade();
            else { fadeRemaining=0; last={}; }
        }
        const int availableCapacity=mode==classic ? std::min(tapeCapacity,static_cast<int>(std::round(sampleRate*classicHistorySeconds))) : tapeCapacity;
        const auto maxLag=static_cast<double>(std::max(0,std::min(tapeValid-1,availableCapacity-2)));
        nextMaxLag=static_cast<double>(std::max(0,std::min(tapeValid,availableCapacity-2)));
        if (mode==loop && !frozen && !history.empty() && valid>=2)
        {
            length=std::min(valid,static_cast<std::size_t>(std::max(2,sliceSamples)));
            anchor=(cursor+history.size()-length)%history.size();
            phase=0; frozen=true;
        }
        if (mode==loop && frozen)
        {
            const auto newLength=std::min(valid,static_cast<std::size_t>(std::max(2,sliceSamples)));
            if (newLength!=length)
            {
                startFade();
                length=newLength;
                anchor=(cursor+history.size()-length)%history.size();
                phase=0.0;
            }
        }
        if (mode==modern && cell!=lastCell)
        {
            startFade(); lag=0.0;
        }
        else if (mode==loop && !freeLoop && cell!=lastCell && length>=2)
        {
            startFade(); phase=0;
        }
        lastCell=cell;
        // In Modern, make above-unity attacks possible using recorded audio
        // rather than trying to read future input. Only re-anchor when the
        // faster head would catch the live writer; keep normal retriggers.
        if (mode==modern && currentSpeed>1.0 && lag<currentSpeed-1.0)
        {
            const auto reserve=std::min(maxLag,static_cast<double>(std::max(2,sliceSamples)));
            if (reserve>=2.0)
            {
                startFade();
                lag=reserve;
            }
        }
        const float step=1.0f/static_cast<float>(fadeSamples);
        mix=std::clamp(mix+(requested?step:-step),0.0f,1.0f);
        // At zero speed a stationary read head must not output DC. Exhausted
        // history fades out rather than repeatedly reading overwritten audio.
        // Smooth this gain independently of the read-head speed: a fast
        // zero crossing must not punch a narrow abrupt hole in the audio.
        speedGain=transportcurves::smoothStationaryGain(static_cast<float>(currentSpeed),speedGain,speedGainSmoothing);
        gain=speedGain;
        if (mode!=loop)
        {
            lag=std::clamp(lag,0.0,maxLag);
            gain*=static_cast<float>(std::clamp((maxLag-lag)/static_cast<double>(fadeSamples),0.0,1.0));
        }
        if (!requested && mix==0.0f) reset();
    }

    template<class ReadLag>
    float render(int channel,float input,ReadLag&& readLag) noexcept
    {
        if (!active()) return input;
        const auto ch=static_cast<std::size_t>(std::clamp(channel,0,1));
        float result=input;
        if (mode==loop)
        {
            if (frozen && length>=2)
            {
                const auto i=static_cast<std::size_t>(phase);
                const auto j=(i+1)%length;
                const auto f=static_cast<float>(phase-static_cast<double>(i));
                const auto a=history[(anchor+i)%history.size()][ch];
                const auto b=history[(anchor+j)%history.size()][ch];
                result=a+(b-a)*f;
            }
        }
        else result=readLag(lag);
        result*=gain;
        if (fadeRemaining>0)
        {
            const auto t=1.0f-static_cast<float>(fadeRemaining)/static_cast<float>(fadeSamples);
            result=from[ch]+(result-from[ch])*t;
        }
        last[ch]=result;
        return result;
    }

    void advance() noexcept
    {
        if (!active()) { achievedSpeed=1.0; return; }
        if (fadeRemaining>0) --fadeRemaining;
        if (mode!=loop)
        {
            const auto next=std::clamp(lag+1.0-currentSpeed,0.0,nextMaxLag);
            achievedSpeed=1.0+lag-next;
            lag=next;
        }
        else if (frozen && length>=2)
        {
            achievedSpeed=currentSpeed;
            phase+=currentSpeed;
            // A signed speed can cross either end of the captured slice.
            // The speed is bounded to [-1,2], length is at least two.
            if (phase>=static_cast<double>(length))
            {
                phase-=static_cast<double>(length);
                startFade();
            }
            else if (phase<0.0)
            {
                phase+=static_cast<double>(length);
                startFade();
            }
        }
        else achievedSpeed=1.0;
    }

private:
    void startFade() noexcept { from=last; fadeRemaining=fadeSamples; }
    std::vector<std::array<float,2>> history;
    std::size_t cursor=0,valid=0,anchor=0,length=0;
    double sampleRate=48000.0, lag=0.0,phase=0.0,currentSpeed=1.0,achievedSpeed=1.0,nextMaxLag=0.0;
    int fadeSamples=240,fadeRemaining=0,mode=classic;
    std::int64_t lastCell=0;
    bool running=false,frozen=false;
    float mix=0,gain=1,speedGain=1,speedGainSmoothing=1;
    std::array<float,2> last{},from{};
};
}
