#pragma once
#include "SimulantMediaCommon.h"
#include <vector>

namespace simulantfx::creative
{
enum Control : std::size_t { mode, speed, length, position, grain, fade, output, blend, timing, division, pitch, quantise, direction, scatter, spread, count };
inline constexpr std::array<const char*, 9> modeNames {{ "Variable", "Half", "Quarter", "Reverse", "Scratch", "Stretch", "Freeze", "Stutter", "Loop" }};
inline constexpr std::array<const char*, 11> divisionNames {{ "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1/1" }};
inline constexpr std::array<double, 11> divisionBeats {{ .125, 1.0/6.0, .25, 1.0/3.0, .5, 2.0/3.0, .75, 1.0, 1.5, 2.0, 4.0 }};
inline constexpr std::array<const char*, 6> quantiseNames {{ "Off", "1/16", "1/8", "1/4", "1/2", "1/1" }};
inline constexpr std::array<double, 6> quantiseBeats {{ 0, .25, .5, 1, 2, 4 }};
inline constexpr std::array<const char*, 3> directionNames {{ "Forward", "Reverse", "Ping-Pong" }};
enum Action : unsigned { captureAction = 1u, retrigAction = 2u };
// Next grid boundary, relative to this block. -1 means not yet in this block.
inline int actionOffset(int choice, bool playing, double ppq, double bpm, double sr, int samples) noexcept
{
    if (choice <= 0 || !playing || !std::isfinite(ppq) || !std::isfinite(bpm) || bpm <= 0 || sr <= 0) return 0;
    const double grid = quantiseBeats[static_cast<std::size_t>(std::clamp(choice,1,5))];
    const double phase = ppq / grid;
    const double samplesPerBeat = 60.0 * sr / bpm;
    // A boundary rounded into this block may be fractionally behind PPQ.
    if ((phase-std::floor(phase))*grid*samplesPerBeat <= .5) return 0;
    const double distance = std::max(0.0, (std::ceil(phase - 1.e-10) - phase) * grid);
    const double offset = distance * 60.0 * sr / bpm;
    if (!std::isfinite(offset) || offset >= static_cast<double>(samples) - .5) return -1;
    return static_cast<int>(std::max(0.0, std::round(offset)));
}
inline double syncedLengthMs(float choice, double bpm) noexcept
{
    const auto index = static_cast<std::size_t>(std::lround(std::clamp(std::isfinite(choice) ? choice : 7.0f, 0.0f, 10.0f)));
    bpm = std::isfinite(bpm) ? std::clamp(bpm, 10.0, 1000.0) : 120.0;
    return std::clamp(60000.0 * divisionBeats[index] / bpm, 50.0, 4000.0);
}
inline constexpr std::array<media::Parameter, count> parameters {{
    { "creative_mode", "MODE", "Playback Mode", "Select the buffered playback algorithm.", 0, 8, 1, 1, "" },
    { "creative_speed", "SPEED", "Playback Speed", "Playback ratio for Variable, Scratch and Stretch; signed values reverse playback.", -200, 200, 1, 100, "%" },
    { "creative_length", "LENGTH", "Playback Length", "Length of the captured loop or the available scratch and stretch history.", 50, 2000, 1, 500, "ms" },
    { "creative_position", "POSITION", "Playback Position", "Choose a position in the recent history or captured segment.", 0, 100, 1, 0, "%" },
    { "creative_grain", "GRAIN", "Playback Grain", "Set granular window length or the repeated Stutter fragment duration.", 10, 250, 1, 80, "ms" },
    { "creative_fade", "FADE", "Playback Fade", "Adjust grain overlap shape and loop-seam crossfade duration.", 0, 100, 1, 50, "%" },
    { "creative_output", "GAIN", "Playback Gain", "Trim the creative playback signal before local blend.", -18, 18, .1f, 0, "dB" },
    { "creative_blend", "BLEND", "Playback Blend", "Mix incoming audio with buffered playback.", 0, 100, 1, 100, "%" },
    { "creative_timing", "SYNC", "Playback Sync", "Use free capture length or tempo-matched note divisions; not transport-grid quantisation.", 0, 1, 1, 0, "" },
    { "creative_division", "DIVISION", "Playback Division", "Set the synced capture duration; Loop repeats at this period within the 50 to 4000 ms limit.", 0, 10, 1, 7, "" },
    { "creative_pitch", "PITCH", "Playback Pitch", "Transpose Stretch grains independently of playback speed, from minus to plus one octave.", -12, 12, 1, 0, "st" },
    { "creative_quantise", "QUANTISE", "Playback Quantise", "Schedule manual capture and retrigger at the next host beat division; Off acts immediately.", 0, 5, 1, 0, "" },
    { "creative_direction", "DIRECTION", "Playback Direction", "Play held Stutter and Loop fragments forward, in reverse or alternating directions.", 0, 2, 1, 0, "" },
    { "creative_scatter", "SCATTER", "Playback Scatter", "Randomise grain source positions within available audio history.", 0, 100, 1, 0, "%" },
    { "creative_spread", "SPREAD", "Playback Spread", "Offset stereo grain read positions for wider granular textures.", 0, 100, 1, 0, "%" }
}};
// Mode-specific applicability, shared by the editor. Values remain saved.
inline constexpr bool usesLength(int m) noexcept { return m>=4 && m<=8; }
inline constexpr bool usesControl(int m, Control c) noexcept
{
    switch(c)
    {
        case speed: return m==0 || m==4 || m==5;
        case pitch: return m==5;
        case length: case division: case timing: case position: return usesLength(m);
        case grain: return m!=8;
        case quantise: return m>=6;
        case direction: return m>=7;
        case scatter: case spread: return m<=6;
        default: return true;
    }
}
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }

// Original causal two-grain playback; no audio-thread allocation. The rolling
// modes read recent history, while Freeze/Stutter/Loop hold a captured window.
class Engine final
{
public:
    void prepare(double rateHz)
    {
        sr = media::rate(rateHz);
        capacity = static_cast<std::size_t>(std::ceil(sr * 9.0)) + 8;
        freeCapacity = static_cast<std::size_t>(std::ceil(sr * 5.0)) + 8;
        for (auto& h : history) h.assign(capacity, 0.0f);
        smooth.prepare(sr); wetCoefficient = media::timePole(sr, 10.0f);
        reset(); setControls(defaults(), true);
    }
    void reset() noexcept
    {
        written = 0; writeIndex = valid = 0; activeMode = -1;
        grains = {}; captured = false; loopPhase = 0; source = 0;
        wetFade = 0; sourceValid = false;
        pending = 0; countdown = -1; activeDirection = 0; fadeRemaining = 0;
        lastOut = {}; fadeFrom = {}; random = {}; freezeOffset = {}; freezePhase = {{-1.0,-1.0}};
    }
    void setControls(Controls c, bool immediate = false, double bpm = 120.0, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c, parameters);
        const bool sync = c[timing] >= .5f;
        const float effectiveLength = sync ? static_cast<float>(syncedLengthMs(c[division], bpm)) : c[length];
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == smooth.previous && effectiveLength == smooth.target[length]) return;
        smooth.previous = c; smooth.target = c;
        smooth.target[length] = effectiveLength;
        smooth.target[pitch] = std::exp2(c[pitch] / 12.0f);
        for (auto i : { speed, position, fade, blend, scatter, spread }) smooth.target[i] = media::pct(c[i]);
        smooth.target[output] = media::gain(c[output]);
        if (immediate) smooth.current = smooth.target;
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; if(hard[length]||hard[timing]||hard[division]) smooth.current[length]=smooth.target[length]; }
    }
    bool hasPendingAction() const noexcept { return pending != 0; }
    void cancelActions() noexcept { pending=0; countdown=-1; }
    void beginBlock(unsigned actions, bool playing, double ppq, double bpm, int samples) noexcept
    {
        const int selected = static_cast<int>(std::lround(smooth.target[mode]));
        if (selected < 6 || selected != activeMode) pending = 0;
        if (selected >= 6) pending |= actions;
        countdown = pending ? actionOffset(static_cast<int>(std::lround(smooth.target[quantise])), playing, ppq, bpm, sr, samples) : -1;
    }
    void process(float& left, float& right, bool stereoInput, bool externalRetrigger=false) noexcept
    {
        if (!capacity) return;
        smooth.tick(); const auto& c = smooth.current;
        const int selected = std::clamp(static_cast<int>(std::lround(smooth.target[mode])), 0, 8);
        if (selected != activeMode)
        {
            activeMode = selected; captured = false; loopPhase = 0; grains = {};
            sourceValid = false; wetFade = 0;
            freezePhase = {{-1.0,-1.0}}; freezeOffset = {};
            activeDirection = static_cast<int>(std::lround(smooth.target[direction]));
        }
        if (countdown == 0 && pending)
        {
            const auto actions = pending; pending = 0;
            if (selected >= 6 && (actions & captureAction))
            {
                startFade(); written = 0; writeIndex = valid = 0;
                captured = false; loopPhase = 0; wetFade = 0;
                freezePhase = {{-1.0,-1.0}}; freezeOffset = {};
            }
            else if (selected >= 6 && captured && (actions & retrigAction))
            {
                startFade(); loopPhase = 0; freezePhase = {{-1.0,-1.0}}; freezeOffset = {};
            }
        }
        if (countdown >= 0) --countdown;
        if(externalRetrigger && selected>=6 && captured)
        {
            startFade(); loopPhase=0; freezePhase={{-1.0,-1.0}}; freezeOffset={};
        }
        const int newDirection = selected >= 7 ? static_cast<int>(std::lround(smooth.target[direction])) : 0;
        if (newDirection != activeDirection)
        {
            if (selected >= 7 && captured) startFade();
            activeDirection = newDirection; loopPhase = 0;
        }
        const bool held = selected >= 6;
        const bool sync = smooth.target[timing] >= .5f;
        // Keep the original five-second rolling history in FREE mode.
        const std::size_t historyLimit = sync ? capacity : freeCapacity;
        valid = std::min(valid, historyLimit);
        if (!held || !captured)
        {
            history[0][writeIndex] = media::safe(left);
            history[1][writeIndex] = media::safe(stereoInput ? right : left);
            if (++writeIndex == capacity) writeIndex = 0;
            ++written; if (valid < historyLimit) ++valid;
        }
        const double latest = static_cast<double>(written) - 1.0;
        const double oldest = static_cast<double>(written - valid);
        const double n = std::max(8.0, sr * c[length] * .001);
        const double gsize = std::max(8.0, sr * c[grain] * .001);
        const double offset = c[position] * n;
        const bool syncedLoop = selected == 8 && sync;
        const double seamReserve = syncedLoop ? std::min(n * .45, sr * .020) : 0.0;
        // For a new synced capture, reserve the target length as well as the
        // smoothed length so a growing capture cannot latch too early.
        const double targetN = sync ? std::max(n, sr * smooth.target[length] * .001) : n;
        const double targetOffset = sync ? std::max(offset, targetN * smooth.target[position]) : offset;
        const double targetReserve = syncedLoop ? std::min(targetN * .45, sr * .020) : 0.0;
        if (held && !captured && static_cast<double>(valid) >= targetN + targetOffset + targetReserve + 4.0)
            captured = true;
        bool ready = false;
        float wl = left, wr = right;
        if (held && captured)
        {
            const double reserve = syncedLoop ? std::min(seamReserve, std::max(0.0, static_cast<double>(valid) - 11.0)) : 0.0;
            const double span = std::max(8.0, std::min(n, static_cast<double>(valid) - 3.0 - reserve));
            const double end = std::clamp(latest - offset, oldest + span + reserve, latest);
            const double begin = end - span;
            const double section = selected == 8 ? span : std::min(span, gsize);
            const double start = selected == 6 ? begin + (span - section) * c[position] : begin;
            const double cross = std::min(section * .45, std::max(1.0, sr * .020 * c[fade]));
            const double period = selected >= 7 && activeDirection == 2 ? 2.0 * section
                : selected == 6 || syncedLoop ? section : std::max(1.0, section - cross);
            const double seamStart = syncedLoop ? start - cross : start;
            if (loopPhase >= period) loopPhase = std::fmod(loopPhase, period);
            if (selected == 6 && c[scatter] > 0.0f)
            {
                const double a = std::fmod(loopPhase, section), b = std::fmod(a+section*.5,section);
                const std::array<double,2> phases {{a,b}};
                for (std::size_t j=0;j<2;++j)
                {
                    if (freezePhase[j] < 0 || phases[j] < freezePhase[j])
                        freezeOffset[j] = random.bipolar() * c[scatter] * span * .5;
                    freezePhase[j] = phases[j];
                }
            }
            else { freezeOffset = {}; freezePhase = {{-1.0,-1.0}}; }
            const auto play = [&](std::size_t ch) noexcept
            {
                // Seam overlap: play from cross onward, crossfade the tail into
                // the start, then wrap back to cross without a discontinuity.
                if (selected == 6)
                {
                    // A stationary overlapping grain cloud, rather than a single
                    // repeated fragment as used by Stutter.
                    const double a = std::fmod(loopPhase, section);
                    const double b = std::fmod(a + section * .5, section);
                    const float w = static_cast<float>(1.0 - std::abs(2.0 * a / section - 1.0));
                    const float shaped = media::mix(w, w*w*(3.0f-2.0f*w), c[fade]);
                    if (c[scatter] == 0.0f && c[spread] == 0.0f)
                        return media::mix(read(ch, start + b), read(ch, start + a), shaped);
                    const double shift = stereoInput ? (ch == 0 ? -1.0 : 1.0) * c[spread] * std::min(section*.25,sr*.020) : 0.0;
                    const auto at = [&](double phase, std::size_t j) noexcept
                    { return read(ch, std::clamp(start+phase+freezeOffset[j]+shift,begin,end)); };
                    return media::mix(at(b,1),at(a,0),shaped);
                }
                if (activeDirection == 2)
                    return read(ch, start + (loopPhase < section ? loopPhase : 2.0*section-loopPhase));
                const double index = loopPhase + cross;
                const double t = std::clamp((index - period) / cross, 0.0, 1.0);
                if (activeDirection == 1)
                    return media::mix(read(ch, seamStart + period + cross - index),
                                      read(ch, seamStart + period + cross - (index - period)), static_cast<float>(t));
                return media::mix(read(ch, seamStart + index), read(ch, seamStart + index - period), static_cast<float>(t));
            };
            wl = play(0); wr = stereoInput ? play(1) : wl;
            loopPhase += 1.0; ready = true;
        }
        else if (!held && static_cast<double>(valid) >= 3.0 * gsize + 8.0)
        {
            const double ratio = selected == 1 ? .5 : selected == 2 ? .25 : selected == 3 ? -1.0 : static_cast<double>(c[speed]);
            const double pitch = selected == 5 ? static_cast<double>(c[creative::pitch]) : ratio;
            const double safeEnd = latest - 2.0 * gsize - 2.0;
            const double safeStart = oldest + 2.0 * gsize + 2.0;
            if (safeEnd >= safeStart)
            {
                const double anchor = std::max(safeStart, safeEnd - (selected == 4 || selected == 5 ? offset : 0.0));
                const auto scatterAnchor = [&](double base) noexcept
                {
                    if (c[scatter] == 0.0f) return base;
                    return std::clamp(base + random.bipolar() * c[scatter] * (safeEnd-safeStart)*.5, safeStart, safeEnd);
                };
                if (!sourceValid)
                {
                    source = anchor; sourceValid = true;
                    grains[0] = { scatterAnchor(anchor), 0.0, gsize, pitch };
                    grains[1] = { scatterAnchor(anchor), gsize * .5, gsize, pitch };
                }
                const auto play = [&](std::size_t ch) noexcept
                {
                    float sum = 0, weight = 0;
                    for (const auto& head : grains)
                    {
                        const double p = std::clamp(head.age / head.duration, 0.0, 1.0);
                        const float triangle = static_cast<float>(1.0 - std::abs(2.0 * p - 1.0));
                        const float w = media::mix(triangle, triangle * triangle * (3.0f - 2.0f * triangle), c[fade]);
                        const double shift = stereoInput && c[spread] > 0.0f ? (ch == 0 ? -1.0 : 1.0) * c[spread] * std::min(head.duration*.25,sr*.020) : 0.0;
                        sum += w * read(ch, head.anchor + (head.age - head.duration * .5) * head.ratio + shift);
                        weight += w;
                    }
                    return sum / std::max(weight, 1.0e-6f);
                };
                wl = play(0); wr = stereoInput ? play(1) : wl;
                for (auto& head : grains)
                {
                    if (++head.age >= head.duration)
                    {
                        double next = anchor;
                        if (selected == 5)
                        {
                            source += ratio * gsize * .5;
                            const double lower = std::max(safeStart, safeEnd - n);
                            if (source < lower || source > safeEnd) source = ratio < 0 ? safeEnd : lower;
                            next = source;
                        }
                        // Scratch follows POSITION; changing it scrubs the rolling history.
                        head = { scatterAnchor(next), 0.0, gsize, pitch };
                    }
                }
                ready = true;
            }
        }
        wetFade += wetCoefficient * ((ready ? 1.0f : 0.0f) - wetFade);
        const float amount = c[blend] * wetFade;
        left = media::mix(left, wl * c[output], amount);
        right = stereoInput ? media::mix(right, wr * c[output], amount) : left;
        if (fadeRemaining > 0)
        {
            const float t = 1.0f - static_cast<float>(fadeRemaining)/static_cast<float>(fadeSamples());
            left = media::mix(fadeFrom[0],left,t); right = stereoInput ? media::mix(fadeFrom[1],right,t) : left;
            --fadeRemaining;
        }
        lastOut = {{left,right}};
    }
private:
    int fadeSamples() const noexcept { return std::max(1, static_cast<int>(sr*.005)); }
    void startFade() noexcept { fadeFrom=lastOut; fadeRemaining=fadeSamples(); }
    unsigned pending=0; int countdown=-1, activeDirection=0, fadeRemaining=0;
    media::Random random;
    std::array<float,2> lastOut{}, fadeFrom{};
    std::array<double,2> freezeOffset{}, freezePhase{{-1.0,-1.0}};
    struct Head { double anchor = 0, age = 0, duration = 1, ratio = 1; };
    float read(std::size_t channel, double sample) const noexcept
    {
        const double first = static_cast<double>(written - valid), last = static_cast<double>(written - 1);
        sample = std::clamp(sample, first, last);
        const auto index = static_cast<std::uint64_t>(sample);
        const auto next = std::min(index + 1, written - 1);
        return media::mix(history[channel][static_cast<std::size_t>(index % capacity)],
                          history[channel][static_cast<std::size_t>(next % capacity)],
                          static_cast<float>(sample - static_cast<double>(index)));
    }
    double sr = 44100.0, loopPhase = 0, source = 0;
    std::size_t capacity = 0, freeCapacity = 0, writeIndex = 0, valid = 0;
    std::uint64_t written = 0;
    int activeMode = -1;
    bool captured = false, sourceValid = false;
    float wetFade = 0, wetCoefficient = 0;
    std::array<Head, 2> grains {};
    std::array<std::vector<float>, 2> history;
    media::Smooth<count> smooth;
};
}
