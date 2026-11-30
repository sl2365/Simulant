#pragma once
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace simulantfx::media
{
// Validity tracking makes waking a sleeping delay O(1), without clearing memory.
class DelayLine
{
public:
    void prepare(std::size_t capacity) { data.assign(std::max<std::size_t>(capacity, 4), 0.0f); reset(); }
    void reset() noexcept { cursor = valid = 0; }
    float read(float delay) const noexcept
    {
        if (data.empty()) return 0.0f;
        delay = std::clamp(delay, 1.0f, static_cast<float>(data.size() - 2));
        const auto n = static_cast<std::size_t>(delay);
        const auto sample = [this](std::size_t age) noexcept {
            if (age > valid) return 0.0f;
            return data[cursor >= age ? cursor - age : cursor + data.size() - age];
        };
        const float a = sample(n), b = sample(n + 1);
        return a + (delay - static_cast<float>(n)) * (b - a);
    }
    void push(float x) noexcept
    {
        data[cursor] = x;
        if (++cursor == data.size()) cursor = 0;
        if (valid < data.size()) ++valid;
    }
private:
    std::vector<float> data;
    std::size_t cursor = 0, valid = 0;
};
}
