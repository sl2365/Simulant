#pragma once
#include <cstdint>

namespace dca::interfaceState
{
// A single endpoint-inclusive mapping for all action dropdowns. Empty
// lists have no selection. 64-bit arithmetic also handles large lists.
constexpr int ccIndex(int cc, int count) noexcept
{
    if (count <= 0) return -1;
    cc = cc < 0 ? 0 : (cc > 127 ? 127 : cc);
    return static_cast<int>((static_cast<std::int64_t>(cc) * (count - 1) + 63) / 127);
}

// Relative MIDI CC (two's complement, 1/127 for a single clockwise/
// counter-clockwise tick). 0 and the ambiguous midpoint 64 are neutral.
constexpr int relativeNudgeDelta(int cc) noexcept
{
    return cc > 0 && cc < 64 ? cc : (cc > 64 && cc < 128 ? cc - 128 : 0);
}

// A circular nudge uses the source cell before the rotation. Reduce the
// signed displacement first so even large encoder movements are safe.
constexpr int nudgeSourceIndex(int index, int displacement, int count) noexcept
{
    return count > 0 ? (index - displacement % count + count) % count : 0;
}

// Explicitly unlocking at the default must not immediately re-lock. A
// subsequent departure and return restores the lock automatically.
constexpr bool colourLockAfterChange(bool wasLocked, bool previouslyMatched, bool nowMatches) noexcept
{
    return nowMatches && (wasLocked || !previouslyMatched);
}
}
