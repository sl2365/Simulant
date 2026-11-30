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

// Explicitly unlocking at the default must not immediately re-lock. A
// subsequent departure and return restores the lock automatically.
constexpr bool colourLockAfterChange(bool wasLocked, bool previouslyMatched, bool nowMatches) noexcept
{
    return nowMatches && (wasLocked || !previouslyMatched);
}
}
