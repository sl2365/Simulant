#pragma once
#include "SimulantModules.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace simulantfx::mediaDisplay
{
inline constexpr std::array<modules::Id,4> ids {{modules::Id::tape,modules::Id::vhs,modules::Id::wear,modules::Id::noise}};
inline constexpr int slot(modules::Id id) noexcept
{
    for (std::size_t i=0;i<ids.size();++i) if (ids[i]==id) return static_cast<int>(i);
    return -1;
}
inline constexpr std::size_t frameCount = 90;
inline constexpr int framesPerSecond = 30;
inline constexpr float peakScale = 2.0f; // +6.02 dBFS at the waveform boundary
struct Frame { float input=0, output=0, detail=0; };
struct Snapshot
{
    std::array<Frame, frameCount> frames {};
    std::size_t count = 0;
};

// One audio writer and one message-thread reader. Every frame carries its
// sequence tag in the same lock-free word as its data. A reader can never
// mistake an overwritten slot for the requested time slice.
class History final
{
public:
    using Word = std::uint64_t;
    static_assert(std::atomic<Word>::is_always_lock_free, "Display requires lock-free 64-bit atomics");
    History() noexcept { for (auto& slot : slots) slot.store(0, std::memory_order_relaxed); }
    void setRequested(bool on) noexcept
    {
        // Message thread only. Low bit is the requested state, upper bits
        // distinguish hide/reopen even when no audio block ran in between.
        const auto previous = requested.load(std::memory_order_relaxed);
        if ((previous & 1u) != static_cast<unsigned>(on))
            requested.store(previous+1u, std::memory_order_release);
    }
    void prepare(double rate) noexcept
    {
        samplesPerFrame = static_cast<unsigned>(std::max(1.0, std::round((std::isfinite(rate) ? std::clamp(rate, 1.0, 768000.0) : 44100.0) / framesPerSecond)));
        clear();
    }
    // Audio thread only (or the host's stopped prepare/release callbacks).
    void clear() noexcept
    {
        valid = 0; elapsed = 0; inPeak = outPeak = 0; detailPeak = 0.0f;
        published.store(0, std::memory_order_release);
    }
    bool beginBlock(bool enabled) noexcept
    {
        const auto request = requested.load(std::memory_order_acquire);
        if (request != observedRequest) { clear(); observedRequest = request; }
        const bool active = enabled && (request & 1u) != 0;
        if (!active && (valid != 0 || elapsed != 0)) clear();
        return active;
    }
    void record(float inputL, float inputR, float outputL, float outputR, float detail) noexcept
    {
        inPeak = std::max({inPeak, std::abs(inputL), std::abs(inputR)});
        outPeak = std::max({outPeak, std::abs(outputL), std::abs(outputR)});
        detailPeak = std::max(detailPeak, detail);
        if (++elapsed < samplesPerFrame) return;
        const auto peakByte = [](float x) noexcept { return static_cast<Word>(std::lround(std::clamp(x / peakScale, 0.0f, 1.0f)*255.0f)); };
        // Preserve detail peaks above the waveform display scale, with fine resolution near silence.
        const Word detailWord = static_cast<Word>(std::lround(std::sqrt(std::clamp(detailPeak / 128.0f, 0.0f, 1.0f))*65535.0f));
        // The tag wraps only after years of continuous recording. Start a fresh history then.
        if (++sequence == 0) { sequence = 1; valid = 0; }
        const Word word = (static_cast<Word>(sequence) << 32) | peakByte(inPeak)
            | (peakByte(outPeak) << 8) | (detailWord << 16);
        slots[(sequence-1) % frameCount].store(word, std::memory_order_release);
        valid = std::min(valid+1, frameCount);
        published.store((static_cast<Word>(sequence)<<32) | static_cast<Word>(valid), std::memory_order_release);
        elapsed = 0; inPeak = outPeak = 0; detailPeak = 0.0f;
    }
    Word publication() const noexcept { return published.load(std::memory_order_acquire); }
    Snapshot read(Word publicationWord) const noexcept
    {
        Snapshot result;
        const auto newest = static_cast<std::uint32_t>(publicationWord >> 32);
        result.count = std::min(static_cast<std::size_t>(publicationWord & 0xffffffffu), frameCount);
        for (std::size_t i=0; i<result.count; ++i)
        {
            const auto tag = newest - static_cast<std::uint32_t>(result.count-1-i);
            const Word word = slots[(tag-1) % frameCount].load(std::memory_order_acquire);
            if (static_cast<std::uint32_t>(word >> 32) != tag) return {};
            const auto peak = [word](unsigned shift) noexcept { return static_cast<float>((word >> shift)&255u) * (peakScale/255.0f); };
            const float detail = static_cast<float>((word>>16)&65535u)/65535.0f;
            result.frames[i] = {peak(0), peak(8), detail*detail*128.0f};
        }
        // If the latest frame was overwritten or capture cleared mid-read,
        // discard this snapshot rather than paint a stale or mixed history.
        const auto latest = publication();
        const auto latestTag = static_cast<std::uint32_t>(latest >> 32);
        const auto latestCount = static_cast<std::uint32_t>(latest);
        if (latest == 0 || (result.count && (latestTag < newest
            || latestTag-newest >= latestCount
            || static_cast<std::uint32_t>(slots[(newest-1)%frameCount].load(std::memory_order_acquire)>>32) != newest)))
            return {};
        return result;
    }
private:
    std::array<std::atomic<Word>,frameCount> slots {};
    std::atomic<Word> published {0};
    std::atomic<std::uint32_t> requested {0};
    std::uint32_t observedRequest=0;
    std::uint32_t sequence=0;
    std::size_t valid=0;
    unsigned samplesPerFrame=1470, elapsed=0;
    float inPeak=0, outPeak=0, detailPeak=0;
};
}
