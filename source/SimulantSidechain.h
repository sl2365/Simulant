#pragma once
#include <algorithm>
#include <cmath>
namespace simulantfx::sidechain
{
// Common modes: Off, Duck and Gate; index 3 is the module-specific action.
// TapeStop additionally has Freeze at index 4.
enum Mode { off, duck, gate, action, freeze };
struct Settings
{
    int mode=off;
    float threshold=.12589254f, amount=1.0f, attackPole=1.0f, releasePole=1.0f;
};
inline float coefficient(double rate,float ms) noexcept
{
    return static_cast<float>(-std::expm1(-1000.0/((std::max)(1.0,rate)*(std::max)(.1f,ms))));
}
struct Sample { float effect=1.0f; bool active=false, rising=false; };
class Detector
{
public:
    void reset() noexcept { level=0; high=false; active=false; }
    Sample advance(float peak,const Settings& cfg) noexcept
    {
        if(cfg.mode==off){reset();return {};}
        const float cutoff=(std::max)(.000001f,cfg.threshold);
        high=high?peak>=cutoff*.8f:peak>=cutoff;
        level+=(float(high)-level)*(high?cfg.attackPole:cfg.releasePole);
        if(std::abs(level-float(high))<.00001f)level=float(high);
        const bool next=active?level>=.25f:level>=.5f;
        const bool rising=next&&!active; active=next;
        const auto depth=std::clamp(cfg.amount,0.0f,1.0f);
        const float gain=cfg.mode==duck?1.0f-depth*level:cfg.mode==gate?1.0f-depth*(1.0f-level):1.0f;
        return {gain,active,rising};
    }
private:
    float level=0;
    bool high=false,active=false;
};
// A parallel main bus averages the active branches. An individual branch is
// already power-crossfaded with its input; the delta is therefore weighted.
inline float parallelSample(float input,float delta,float weight) noexcept
{ return input+delta/(std::max)(1.0f,weight); }
}
