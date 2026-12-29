#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace simulantfx::transportTiming
{
// Original 0..1 saved values and sound mapping stay intact. Only the GUI
// uses a logarithmic duration axis, avoiding the old near-minimum dead area.
inline float secondsFromControl(float control) noexcept
{
    return 0.05f + 7.95f * std::pow(1.0f - std::clamp(control,0.0f,1.0f),11.152854f);
}
inline float displayFromControl(float control) noexcept
{
    return std::clamp(std::log(secondsFromControl(control)/8.0f) / std::log(0.05f/8.0f),0.0f,1.0f);
}
inline float controlFromDisplay(float position) noexcept
{
    if (position <= 0.0f) return 0.0f;
    if (position >= 1.0f) return 1.0f;
    const float seconds=8.0f*std::pow(0.05f/8.0f,position);
    return 1.0f-std::pow(std::clamp((seconds-0.05f)/7.95f,0.0f,1.0f),1.0f/11.152854f);
}
// Existing indices must never move; new entries are appended. The UI uses a
// separate duration-sorted permutation of these persisted choice indices.
template<class T,std::size_t N>
constexpr std::array<int,N> durationOrder(const std::array<T,N>& values,bool ascending) noexcept
{
    std::array<int,N> order{};
    for (std::size_t i=0;i<N;++i)
    {
        const int index=static_cast<int>(i);
        std::size_t j=i;
        while (j>0 && (ascending ? values[i]<values[static_cast<std::size_t>(order[j-1])]
                                 : values[i]>values[static_cast<std::size_t>(order[j-1])]))
        {
            order[j]=order[j-1];
            --j;
        }
        order[j]=index;
    }
    return order;
}
template<std::size_t N>
constexpr int indexAtRank(const std::array<int,N>& order,int rank) noexcept
{
    return order[static_cast<std::size_t>(std::clamp(rank,0,static_cast<int>(N)-1))];
}
template<std::size_t N>
constexpr int rankOfIndex(const std::array<int,N>& order,int index) noexcept
{
    index=std::clamp(index,0,static_cast<int>(N)-1);
    for (std::size_t i=0;i<N;++i)
        if (order[i]==index) return static_cast<int>(i);
    return 0;
}
// Four-quarter-note bars, with D indicating a dotted note (1.5x).
inline constexpr std::array<const char*,21> transitionNames{
    "4 BAR","2 BAR","1 BAR","1/2","1/2T","1/4","1/4T","1/8","1/8T","1/16","1/16T","1/32","1/32T","1/64",
    "1/1D","1/2D","1/4D","1/8D","1/16D","1/32D","1/64D"};
inline constexpr std::array<float,transitionNames.size()> transitionBeats{
    16.0f,8.0f,4.0f,2.0f,4.0f/3.0f,1.0f,2.0f/3.0f,0.5f,1.0f/3.0f,0.25f,1.0f/6.0f,0.125f,1.0f/12.0f,0.0625f,
    6.0f,3.0f,1.5f,0.75f,0.375f,0.1875f,0.09375f};
inline constexpr auto transitionOrder=durationOrder(transitionBeats,false);
}
