#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace simulantfx::transportcurves
{
inline constexpr int internalPoints = 9;
inline constexpr int defaultPoints = internalPoints;
inline constexpr int endSlot = internalPoints;
inline constexpr int slots = internalPoints + 1;
inline constexpr float missingTrace = -100.0f;
inline float limit(float v, float lo, float hi, float fallback) noexcept
{
    return std::clamp(std::isfinite(v) ? v : fallback, lo, hi);
}
// Y is attenuation for filter/volume; pitch is signed speed, encoded on a
// shared normalised graph: top=2x, 1/3=1x, 2/3=0x, bottom=-1x.
inline float defaultX(int i) noexcept { return i < defaultPoints ? float(i+1)/float(defaultPoints+1) : -1.0f; }
inline float defaultY(int target,int i) noexcept
{
    const float x = i < defaultPoints ? defaultX(i) : .5f;
    return target == 0 ? (1.0f+x)/3.0f : x;
}
inline float pitchSpeed(float y) noexcept { return 2.0f-3.0f*y; }
// Scale the deviation from normal playback, not the absolute speed.
inline float applyPitchAmount(float speed, float amount) noexcept
{
    return amount >= 1.0f ? speed : 1.0f + (speed - 1.0f) * amount;
}
inline float pitchY(float speed) noexcept { return (2.0f-speed)/3.0f; }
struct Point { float x=0, y=0, shape=0; int slot=-1; };
struct Curve
{
    std::array<Point,internalPoints+2> points{};
    int count=0;
    float evaluate(float x) const noexcept
    {
        x=limit(x,0,1,0);
        for(int i=1;i<count;++i)
        {
            const auto& a=points[static_cast<std::size_t>(i-1)];
            const auto& b=points[static_cast<std::size_t>(i)];
            if(x<=b.x || i==count-1)
            {
                float t=std::clamp((x-a.x)/std::max(0.00001f,b.x-a.x),0.0f,1.0f);
                // Monotonic quadratic bend, no overshoot or per-sample pow.
                t+=b.shape*t*(1.0f-t);
                return a.y+(b.y-a.y)*t;
            }
        }
        return 0;
    }
    int segmentSlot(float x) const noexcept
    {
        for(int i=1;i<count;++i) if(x<=points[static_cast<std::size_t>(i)].x) return points[static_cast<std::size_t>(i)].slot;
        return endSlot;
    }
};
inline Curve makeCurve(int target,const std::array<float,slots>& xs,const std::array<float,slots>& ys,const std::array<float,slots>& shapes) noexcept
{
    Curve result;
    result.points[0]={0,target==0?1.0f/3.0f:0.0f,0,-1}; result.count=1;
    for(int i=0;i<internalPoints;++i)
    {
        const auto k=static_cast<std::size_t>(i);
        if(!std::isfinite(xs[k]) || xs[k]<0.0f) continue;
        Point p{limit(xs[k],.001f,.999f,.5f),limit(ys[k],0,1,defaultY(target,i)),limit(shapes[k],-1,1,0),i};
        int j=result.count++;
        while(j>1 && result.points[static_cast<std::size_t>(j-1)].x>p.x)
        { result.points[static_cast<std::size_t>(j)]=result.points[static_cast<std::size_t>(j-1)]; --j; }
        result.points[static_cast<std::size_t>(j)]=p;
    }
    result.points[static_cast<std::size_t>(result.count++)]={1,target==0?2.0f/3.0f:1.0f,limit(shapes[endSlot],-1,1,0),endSlot};
    return result;
}
// The read head may move only within recorded history. A lag of zero means
// today's written sample; the next write extends the range by one sample.
inline double nextLag(double lag,double speed,int valid,int capacity) noexcept
{
    return std::clamp(lag+1.0-speed,0.0,double(std::max(0,std::min(valid,capacity-1))));
}
}
