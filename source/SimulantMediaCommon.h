#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace simulantfx::media
{
struct Parameter
{
    const char* id;
    const char* label;
    const char* name;
    const char* help;
    float minimum, maximum, interval, initial;
    const char* unit;
};
template<std::size_t N>
std::array<float, N> defaults(const std::array<Parameter, N>& p) noexcept
{
    std::array<float, N> c {};
    for (std::size_t i = 0; i < N; ++i) c[i] = p[i].initial;
    return c;
}
template<std::size_t N>
void sanitise(std::array<float, N>& c, const std::array<Parameter, N>& p) noexcept
{
    for (std::size_t i = 0; i < N; ++i)
        c[i] = std::clamp(std::isfinite(c[i]) ? c[i] : p[i].initial, p[i].minimum, p[i].maximum);
}
inline double rate(double sr) noexcept { return std::isfinite(sr) ? std::clamp(sr, 8000.0, 384000.0) : 44100.0; }
inline float pole(double sr, float hz) noexcept
{
    return static_cast<float>(-std::expm1(-6.283185307179586 * std::clamp(static_cast<double>(hz), 0.1, sr * .45) / sr));
}
inline float timePole(double sr, float ms) noexcept { return static_cast<float>(-std::expm1(-1000.0 / (sr * ms))); }
inline float safe(float x) noexcept { return std::clamp(std::isfinite(x) ? x : 0.0f, -64.0f, 64.0f); }
inline float mix(float a, float b, float t) noexcept { return a + t * (b - a); }
inline float gain(float db) noexcept { return std::pow(10.0f, db * .05f); }
inline float pct(float value) noexcept { return value * .01f; }
inline void advance(double& phase, double hz, double sr) noexcept { phase += hz / sr; if (phase >= 1.0) phase -= 1.0; }
inline float sine(double phase) noexcept { return static_cast<float>(std::sin(6.283185307179586 * phase)); }
struct Random
{
    std::uint32_t state = 0x41c64e6du;
    float unit() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return static_cast<float>(state >> 8) / 16777216.0f; }
    float bipolar() noexcept { return unit() * 2.0f - 1.0f; }
};
template<std::size_t N>
struct Smooth
{
    std::array<float, N> current {}, target {}, previous {};
    float coefficient = 0;
    void prepare(double sr) noexcept { coefficient = timePole(sr, 20.0f); }
    void tick() noexcept { for (std::size_t i = 0; i < N; ++i) current[i] += coefficient * (target[i] - current[i]); }
};
}
