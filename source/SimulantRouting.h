#pragma once

#include "SimulantModules.h"
#include <algorithm>
#include <cstdint>

namespace simulantfx::routing
{
using Id = modules::Id;
inline constexpr std::size_t count = modules::index(Id::routing);
using Order = std::array<Id, count>;
using Packed = std::uint64_t;
static_assert(count == 13 && count * 4 < 64);
inline constexpr Order factoryOrder {{ Id::transport, Id::playback, Id::tape,
    Id::vinyl, Id::vhs, Id::motion, Id::wear, Id::noise, Id::digital,
    Id::tone, Id::dynamics, Id::space, Id::echo }};

constexpr Packed pack(const Order& order) noexcept
{
    Packed value = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto id = static_cast<Packed>(order[i]);
        if (id >= count) return 0;
        value |= id << (4 * i);
    }
    return value;
}
inline constexpr Packed factoryPacked = pack(factoryOrder);

constexpr bool valid(Packed value) noexcept
{
    if ((value >> (4 * count)) != 0) return false;
    unsigned seen = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto id = static_cast<unsigned>((value >> (4 * i)) & 15u);
        if (id >= count || (seen & (1u << id))) return false;
        seen |= 1u << id;
    }
    return true;
}

// State is stored as an unsigned decimal string. Reject malformed and
// out-of-range input before decoding; no partial parse or signed wrap.
constexpr Packed parseDecimal(const char* text) noexcept
{
    if (text == nullptr || *text == '\0') return factoryPacked;
    constexpr Packed maximum = (Packed{1} << (4 * count)) - 1;
    Packed value = 0;
    std::size_t digits = 0;
    for (; *text != '\0'; ++text)
    {
        if (++digits > 16 || *text < '0' || *text > '9') return factoryPacked;
        const auto digit = static_cast<Packed>(*text - '0');
        if (value > (maximum - digit) / 10) return factoryPacked;
        value = value * 10 + digit;
    }
    return valid(value) ? value : factoryPacked;
}

constexpr Order unpack(Packed value) noexcept
{
    if (!valid(value)) return factoryOrder;
    Order order {};
    for (std::size_t i = 0; i < count; ++i)
        order[i] = static_cast<Id>((value >> (4 * i)) & 15u);
    return order;
}

inline Order moved(Order order, std::size_t from, std::size_t to) noexcept
{
    if (from >= count || to >= count) return order;
    const auto id = order[from];
    if (from < to)
        for (auto i = from; i < to; ++i) order[i] = order[i + 1];
    else
        for (auto i = from; i > to; --i) order[i] = order[i - 1];
    order[to] = id;
    return order;
}

// Audio-thread-only transition. Fade the chain towards its gated input,
// commit a new permutation at zero wet gain, then fade back. No duplicate DSP.
class Transition
{
public:
    void reset(Packed wanted, int fadeSamples, bool parallel = false) noexcept
    {
        active = valid(wanted) ? wanted : factoryPacked;
        order = unpack(active);
        activeParallel=parallel;
        length = (std::max)(1, fadeSamples);
        level = length;
        descending = false;
    }
    int beginChunk(Packed wanted, int maximum, bool parallel = false) noexcept
    {
        if (!valid(wanted)) wanted = factoryPacked;
        if ((wanted != active || parallel != activeParallel) && level == 0)
        {
            active = wanted;
            order = unpack(active);
            activeParallel=parallel;
        }
        descending = wanted != active || parallel != activeParallel;
        return descending ? (std::min)(maximum, level) : maximum;
    }
    float nextGain() noexcept
    {
        if (!descending && level == length) return 1.0f;
        if (descending) level = (std::max)(0, level - 1);
        else level = (std::min)(length, level + 1);
        return static_cast<float>(level) / static_cast<float>(length);
    }
    const Order& currentOrder() const noexcept { return order; }
    bool isParallel() const noexcept { return activeParallel; }
private:
    Packed active = factoryPacked;
    Order order = factoryOrder;
    int length = 1, level = 1;
    bool descending = false, activeParallel=false;
};
}
