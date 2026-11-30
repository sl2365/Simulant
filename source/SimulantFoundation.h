#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace simulantfx::foundation
{
// One audio-thread snapshot per block. The first enabled assignment wins,
// exactly as in the previous slot-by-slot lookup. Negative means unassigned.
template <std::size_t TargetCount>
class TargetDepths
{
public:
    TargetDepths() noexcept { depths.fill(-1.0f); }
    void assign(int choice, float depth) noexcept
    {
        if (choice <= 0 || static_cast<std::size_t>(choice) > TargetCount) return;
        auto& entry = depths[static_cast<std::size_t>(choice - 1)];
        if (entry < 0.0f)
            entry = std::clamp(std::isfinite(depth) ? depth : 0.0f, 0.0f, 1.0f);
    }
    float get(int choice) const noexcept
    {
        return choice > 0 && static_cast<std::size_t>(choice) <= TargetCount
            ? depths[static_cast<std::size_t>(choice - 1)] : -1.0f;
    }
    bool assigned(int choice) const noexcept { return get(choice) >= 0.0f; }
private:
    std::array<float, TargetCount> depths {};
};

inline float boundedSample(float sample, float limit = 64.0f) noexcept
{
    return std::isfinite(sample) ? std::clamp(sample, -limit, limit) : 0.0f;
}

// Preserve exact endpoints: especially dry bypass when the wet signal is loud.
inline float blend(float dry, float wet, float amount) noexcept
{
    if (amount <= 0.0f) return dry;
    if (amount >= 1.0f) return wet;
    return dry + (wet - dry) * amount;
}
}
