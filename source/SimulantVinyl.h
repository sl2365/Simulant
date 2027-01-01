#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace simulantfx::vinyl
{
// Original procedural record model, not a measured cartridge or pressing.
enum Control : std::size_t
{
    rpm, drive, stylus, groove, warp, dust, scratch, crackle, rumble,
    wear, skip, width, output, blend, pressing, cartridge, count
};
struct Parameter
{
    const char* id;
    const char* label;
    const char* name;
    const char* help;
    float minimum, maximum, interval, initial;
    const char* unit;
};
inline constexpr std::array<Parameter, count> parameters {{
    { "vinyl_rpm", "RPM", "Vinyl RPM", "Set record rotation speed; changes tracking response and rotational defect timing.", 0, 2, 1, 0, "" },
    { "vinyl_drive", "DRIVE", "Vinyl Drive", "Increase pressing and groove saturation.", 0, 100, 1, 10, "%" },
    { "vinyl_stylus", "STYLUS", "Vinyl Stylus", "Increase stylus tracking coloration and treble loss.", 0, 100, 1, 15, "%" },
    { "vinyl_groove", "GROOVE", "Vinyl Groove", "Move toward the inner groove with increased high-frequency tracing distortion.", 0, 100, 1, 20, "%" },
    { "vinyl_warp", "WARP", "Vinyl Warp", "Introduce cyclic playback-speed variation from an uneven record.", 0, 100, 1, 0, "%" },
    { "vinyl_dust", "DUST", "Vinyl Dust", "Add repeating angular dust clicks with increasing contact roughness.", 0, 100, 1, 0, "%" },
    { "vinyl_scratch", "SCRATCH", "Vinyl Scratch", "Add a repeating scratch with a longer stylus scrape at high settings.", 0, 100, 1, 0, "%" },
    { "vinyl_crackle", "CRACKLE", "Vinyl Crackle", "Add irregular fine surface impulses and denser crackle at high settings.", 0, 100, 1, 0, "%" },
    { "vinyl_rumble", "RUMBLE", "Vinyl Rumble", "Add low-frequency turntable vibration and motor noise.", 0, 100, 1, 0, "%" },
    { "vinyl_wear", "WEAR", "Vinyl Wear", "Increase worn-groove treble loss and signal-dependent mistracking.", 0, 100, 1, 0, "%" },
    { "vinyl_skip", "SKIP", "Vinyl Skip", "Replay a progressively longer section of the previous revolution; 100% locks one revolution until reduced.", 0, 100, 1, 0, "%" },
    { "vinyl_width", "WIDTH", "Vinyl Width", "Adjust stereo width from mono to exaggerated separation.", 0, 200, 1, 100, "%" },
    { "vinyl_output", "GAIN", "Vinyl Gain", "Trim processed record playback before local blend.", -18, 18, 0.1f, 0, "dB" },
    { "vinyl_blend", "BLEND", "Vinyl Blend", "Blend the incoming signal with simulated record playback.", 0, 100, 1, 100, "%" },
    { "vinyl_pressing", "RECORD", "Vinyl Record", "Select record material and format characteristics; RPM remains independent.", 0, 6, 1, 0, "" },
    { "vinyl_cartridge", "CART", "Vinyl Cartridge", "Select a cartridge and stylus tracking profile.", 0, 5, 1, 1, "" }
}};
inline constexpr std::array<float, 3> rpmValues { 100.0f / 3.0f, 45.0f, 78.0f };
inline constexpr std::array<const char*, 3> rpmNames { "33.3", "45", "78" };
inline constexpr std::array<const char*, 7> pressingNames { "LP", "7-inch", "12-inch", "Shellac", "Picture", "Flexi", "Dubplate" };
inline constexpr std::array<const char*, 6> cartridgeNames { "Conical", "Elliptical", "Line Contact", "Microline", "Ceramic", "DJ" };
// Class-level profiles: nominal bandwidth, bass cutoff, groove headroom,
// tracing susceptibility, surface impulse level, warp susceptibility, bass mono fold.
struct Pressing { float bandwidth, bassCut, driveScale, tracing, surface, warpScale, bassMono; };
inline constexpr std::array<Pressing, 7> pressings {{
    { 18000, 22, 1.0f, 1.0f, 1.0f, 1.0f, .12f },
    { 14500, 42, 1.3f, 1.4f, 1.1f, 1.1f, .28f },
    { 20500, 18, .65f, .65f, .8f, .8f, .08f },
    { 5500, 95, 2.0f, 1.75f, 1.65f, .85f, 1.0f },
    { 13500, 35, 1.25f, 1.25f, 1.45f, 1.25f, .24f },
    { 7800, 110, 1.85f, 1.65f, 1.3f, 1.6f, .55f },
    { 12000, 48, 1.55f, 1.45f, 1.25f, 1.05f, .35f }
}};
// Bandwidth factor, tracing error, broad upper-mid resonance, stereo leakage.
struct Cartridge { float bandwidth, tracing, presence, leakage; };
inline constexpr std::array<Cartridge, 6> cartridges {{
    { .76f, 1.35f, .10f, .13f }, { 1.0f, 1.0f, .06f, .045f },
    { 1.12f, .65f, .12f, .025f }, { 1.22f, .45f, .025f, .012f },
    { .44f, 1.6f, .32f, .30f }, { .86f, 1.18f, .22f, .10f }
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept
{
    Controls c {};
    for (std::size_t i = 0; i < count; ++i) c[i] = parameters[i].initial;
    return c;
}

// A single coherent, compact audio-to-UI snapshot. No editor dependency.
enum class DisplayMode : std::uint32_t { off, normal, buffering, retrace, locked, releasing };
struct DisplayState
{
    float phase = 0, span = 0, amount = 0;
    DisplayMode mode = DisplayMode::off;
    bool dust = false, scratch = false;
};
inline constexpr float retraceStart = .08f;
inline std::uint32_t packDisplay(DisplayState d) noexcept
{
    const auto quantise = [](float x, unsigned max) noexcept {
        return static_cast<std::uint32_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * static_cast<float>(max)));
    };
    return quantise(d.phase, 1023) | (quantise(d.span, 255) << 10)
        | (quantise(d.amount, 255) << 18) | (static_cast<std::uint32_t>(d.mode) << 26)
        | (static_cast<std::uint32_t>(d.dust) << 29) | (static_cast<std::uint32_t>(d.scratch) << 30);
}
inline DisplayState unpackDisplay(std::uint32_t word) noexcept
{
    return { static_cast<float>(word & 1023u) / 1023.0f,
        static_cast<float>((word >> 10) & 255u) / 255.0f,
        static_cast<float>((word >> 18) & 255u) / 255.0f,
        static_cast<DisplayMode>((word >> 26) & 7u),
        ((word >> 29) & 1u) != 0, ((word >> 30) & 1u) != 0 };
}
class Engine final
{
public:
    void prepare(double rate)
    {
        sampleRate = std::isfinite(rate) ? std::clamp(rate, 8000.0, 384000.0) : 44100.0;
        // Enough for one 33 1/3 rpm revolution plus the seam overlap.
        capacity = static_cast<std::size_t>(std::ceil(sampleRate * 1.85)) + 4;
        for (auto& channel : history) channel.assign(capacity, 0.0f);
        smoothing = coefficient(20.0f);
        split = coefficient(2200.0f);
        presenceHi = coefficient(5200.0f);
        presenceLo = coefficient(1500.0f);
        bassSidePole = coefficient(130.0f);
        clickDecay = 1.0f - coefficient(1300.0f);
        scratchDecay = 1.0f - coefficient(180.0f);
        scrapeDecay = static_cast<float>(std::exp(-1.0 / (.009 * sampleRate)));
        dustTailPole = coefficient(540.0f);
        surfacePole = coefficient(3600.0f);
        lockFadeStep = static_cast<float>(1.0 / (.020 * sampleRate));
        seamSamples = std::max<std::size_t>(2, static_cast<std::size_t>(std::lround(.010 * sampleRate)));
        crackleDecay = 1.0f - coefficient(2600.0f);
        rumbleLowCoefficient = coefficient(38.0f);
        rumbleDcCoefficient = coefficient(7.0f);
        reset();
        setControls(defaults(), true);
    }
    // No buffer clearing on the audio thread: history is invalidated by count.
    void reset() noexcept
    {
        phase = 0.0;
        displaySpan = displayAmount = 0.0f;
        displayReady = false;
        position = valid = 0;
        lockedPeriod = 0; lockedOffset = 0.0; lockedRpm = 0.0f; lockMix = 0.0f; lockRequested = false;
        dustTail = scrapeEnvelope = surfaceLow = 0.0f;
        rng = 0x8a7d631bu;
        channels = {};
        dustPulse = scratchPulse = cracklePulse = rumbleLow = rumbleDc = bassSide = 0.0f;
    }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        for (std::size_t i = 0; i < count; ++i)
            c[i] = std::clamp(std::isfinite(c[i]) ? c[i] : parameters[i].initial,
                              parameters[i].minimum, parameters[i].maximum);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == lastControls) return;
        lastControls = c;
        target = c;
        const auto rotation = rpmValues[static_cast<std::size_t>(std::lround(c[rpm]))];
        target[rpm] = rotation / 60.0f;
        target[drive] = c[drive] * 0.01f;
        target[stylus] = c[stylus] * 0.01f;
        target[groove] = c[groove] * 0.01f;
        for (std::size_t i = warp; i <= width; ++i) target[i] *= 0.01f;
        target[output] = std::pow(10.0f, c[output] * 0.05f);
        target[blend] *= 0.01f;
        const auto& record = pressings[static_cast<std::size_t>(std::lround(c[pressing]))];
        const auto& cart = cartridges[static_cast<std::size_t>(std::lround(c[cartridge]))];
        const float speedScale = std::sqrt(rotation / (100.0f / 3.0f));
        const float st = target[stylus], w = target[wear];
        const float bandwidth = std::min(23000.0f, record.bandwidth * cart.bandwidth * speedScale)
            / (1.0f + 1.5f * st + 4.0f * st * st + 6.0f * w * w);
        profileTarget = { coefficient(bandwidth), coefficient(record.bassCut),
            record.driveScale, record.tracing * cart.tracing, record.surface,
            record.warpScale, record.bassMono, cart.presence, cart.leakage };
        if (immediate) { current = target; profile = profileTarget; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) current[i]=target[i]; }
    }
    // Called only by the audio thread, once per host block.
    DisplayState displayState() const noexcept
    {
        const auto mode = lockedPeriod != 0 ? (lockRequested ? DisplayMode::locked : DisplayMode::releasing)
            : ((lockRequested || (current[skip] > .00001f && !displayReady)) ? DisplayMode::buffering
               : (displayAmount > .001f ? DisplayMode::retrace : DisplayMode::normal));
        return { lockedPeriod != 0 ? static_cast<float>(lockedOffset / static_cast<double>(lockedPeriod)) : static_cast<float>(phase),
                 lockedPeriod != 0 ? 1.0f : displaySpan,
                 lockedPeriod != 0 ? lockMix : displayAmount, mode,
                 current[dust] > .00001f, current[scratch] > .00001f };
    }
    void process(float& left, float& right, bool stereo) noexcept
    {
        if (capacity == 0) return;
        for (std::size_t i = 0; i < count; ++i) current[i] += smoothing * (target[i] - current[i]);
        for (std::size_t i = 0; i < profile.size(); ++i) profile[i] += smoothing * (profileTarget[i] - profile[i]);
        const float dryL = left, dryR = right;
        const double previous = phase;
        phase += static_cast<double>(current[rpm]) / sampleRate;
        if (phase >= 1.0) phase -= 1.0;
        const auto crossed = [previous, this](double angle) noexcept
        {
            return phase >= previous ? previous < angle && phase >= angle
                                     : previous < angle || phase >= angle;
        };
        // Fixed angular defects: their spacing follows RPM, not random time.
        constexpr std::array<double, 7> dustAngles { .047, .129, .281, .394, .573, .694, .913 };
        constexpr std::array<float, 7> dustLevels { .7f, -.45f, .8f, -.7f, .35f, .55f, -.9f };
        for (std::size_t i = 0; i < dustAngles.size(); ++i)
            if (crossed(dustAngles[i])) dustPulse += dustLevels[i];
        if (crossed(.217)) { scratchPulse += 1.0f; scrapeEnvelope = 1.0f; }
        if (crossed(.221)) scratchPulse -= .65f;
        const float crack = current[crackle];
        if (crack > 0.00001f && random01() < (12.0f + 110.0f * crack + 145.0f * crack * crack) / static_cast<float>(sampleRate))
            cracklePulse = std::clamp(cracklePulse + random01() * 2.0f - 1.0f, -2.0f, 2.0f);
        const float noise = random01() * 2.0f - 1.0f;
        surfaceLow += surfacePole * (noise - surfaceLow);
        dustTail += dustTailPole * (dustPulse - dustTail);
        rumbleLow += rumbleLowCoefficient * (noise - rumbleLow);
        rumbleDc += rumbleDcCoefficient * (rumbleLow - rumbleDc);
        const float angle = static_cast<float>(phase * 6.283185307179586);
        const float warped = current[warp] > 0.00001f ? (1.0f + std::sin(angle)) * 0.0035f * current[warp] * profile[warpProfile] : 0.0f;
        const float warpDelay = warped * static_cast<float>(sampleRate);
        // Extend the retrace progressively; the top endpoint freezes a full
        // revolution. Freeze the ring in place rather than copying it in process().
        const float sk = current[skip];
        const float revolution = static_cast<float>(sampleRate) / current[rpm];
        // Subtle first few percent, then an unmistakable replacement rather
        // than a brief parallel echo. One window per physical revolution.
        const float retraceLength = .12f + .78f * sk;
        displayReady = revolution + warpDelay < static_cast<float>(valid);
        float skipAmount = 0.0f;
        if (sk > 0.0f && displayReady)
        {
            const float localPhase = static_cast<float>(phase) - retraceStart;
            const float edge = std::min(retraceLength * .2f, .010f * current[rpm]);
            const float t = std::clamp(std::min(localPhase, retraceLength - localPhase) / edge, 0.0f, 1.0f);
            const float depth = std::min(1.0f, sk * 4.0f);
            skipAmount = depth * t * t * (3.0f - 2.0f * t);
        }
        displaySpan = sk > .00001f ? retraceLength : 0.0f;
        displayAmount = skipAmount;
        // Use the unsmoothed endpoint for the mode decision, with a small
        // hysteresis band so modulation near maximum does not chatter.
        if (target[skip] >= .9995f) lockRequested = true;
        else if (target[skip] <= .995f) lockRequested = false;
        if (lockedPeriod == 0 && lockRequested)
        {
            const auto period = static_cast<std::size_t>(std::lround(revolution));
            if (valid >= period + seamSamples + 1)
            {
                lockedPeriod = period;
                lockedOffset = 0.0;
                lockedRpm = current[rpm];
            }
        }
        if (lockedPeriod != 0)
            lockMix = lockRequested ? std::min(1.0f, lockMix + lockFadeStep)
                                    : std::max(0.0f, lockMix - lockFadeStep);
        if (lockedPeriod != 0 && !lockRequested && lockMix == 0.0f)
        {
            lockedPeriod = 0;
            valid = 0; // Do not retrace stale pre-lock audio on release.
        }
        const float d = current[dust], sc = current[scratch];
        const float scrape = scrapeEnvelope * (noise - surfaceLow);
        const float surface = profile[surfaceProfile] * (d * dustPulse * .16f
                            - .045f * d * d * dustTail
                            + sc * scratchPulse * .28f
                            + .12f * sc * sc * scrape
                            + crack * cracklePulse * (.14f + .035f * crack));
        const float motor = current[rumble] > 0.00001f
            ? current[rumble] * (.36f * (rumbleLow - rumbleDc) + .018f * std::sin(angle * 24.0f))
            : 0.0f;
        if (lockedPeriod == 0)
        {
            history[0][position] = safe(dryL);
            history[1][position] = stereo ? safe(dryR) : history[0][position];
        }
        const auto playback = [&](std::size_t ch) noexcept
        {
            if (lockedPeriod != 0)
            {
                float offset = static_cast<float>(lockedOffset) - warpDelay;
                if (offset < 0.0f) offset += static_cast<float>(lockedPeriod);
                const float seam = static_cast<float>(seamSamples);
                const float main = read(ch, static_cast<float>(lockedPeriod) + seam - offset);
                // First seamSamples of the cycle crossfade the captured tail
                // into its beginning. The loop length is exactly one revolution.
                float loop = main;
                if (offset < seam)
                {
                    const float tail = read(ch, std::max(1.0f, seam - offset));
                    const float t = offset / seam;
                    const float smooth = t * t * (3.0f - 2.0f * t);
                    loop = tail + smooth * (main - tail);
                }
                const float live = safe(ch == 0 || !stereo ? dryL : dryR);
                return shape(lockMix >= 1.0f ? loop : live + lockMix * (loop - live), channels[ch]);
            }
            const float x = read(ch, warpDelay);
            if (skipAmount <= 0.0f) return shape(x, channels[ch]);
            const float repeat = read(ch, revolution + warpDelay);
            return shape(skipAmount >= 1.0f ? repeat : x + skipAmount * (repeat - x), channels[ch]);
        };
        float wetL = playback(0) + surface + motor;
        float wetR = stereo ? playback(1) + surface * .83f + motor : wetL;
        if (stereo)
        {
            const float mid = (wetL + wetR) * .5f;
            const float rawSide = (wetL - wetR) * .5f;
            bassSide += bassSidePole * (rawSide - bassSide);
            const float side = (rawSide - profile[bassMonoProfile] * bassSide)
                * (1.0f - profile[leakageProfile]) * current[width];
            wetL = mid + side; wetR = mid - side;
        }
        const auto mix = [this](float dry, float wet) noexcept {
            if (current[blend] <= 0.0f) return dry;
            if (current[blend] >= 1.0f) return wet;
            return dry + current[blend] * (wet - dry);
        };
        left = mix(dryL, wetL * current[output]);
        right = stereo ? mix(dryR, wetR * current[output]) : left;
        dustPulse *= clickDecay; scratchPulse *= scratchDecay; cracklePulse *= crackleDecay;
        if (std::abs(dustPulse) < 1.0e-12f) dustPulse = 0.0f;
        if (std::abs(scratchPulse) < 1.0e-12f) scratchPulse = 0.0f;
        if (std::abs(cracklePulse) < 1.0e-12f) cracklePulse = 0.0f;
        scrapeEnvelope *= scrapeDecay;
        if (scrapeEnvelope < 1.0e-12f) scrapeEnvelope = 0.0f;
        if (lockedPeriod != 0)
        {
            lockedOffset += static_cast<double>(current[rpm]) / lockedRpm;
            if (lockedOffset >= static_cast<double>(lockedPeriod))
                lockedOffset -= static_cast<double>(lockedPeriod);
        }
        else
        {
            if (++position == capacity) position = 0;
            if (valid < capacity - 1) ++valid;
        }
    }
private:
    struct Channel { float low = 0, trackingLow = 0, trackingLow2 = 0, bass = 0, presenceHigh = 0, presenceLow = 0, previousHigh = 0; };
    enum ProfileIndex : std::size_t { trackingProfile, bassProfile, driveProfile, tracingProfile, surfaceProfile, warpProfile, bassMonoProfile, presenceProfile, leakageProfile, profileCount };
    std::array<float, profileCount> profile {}, profileTarget {};
    std::array<Channel, 2> channels {};
    std::array<std::vector<float>, 2> history;
    Controls current {}, target {}, lastControls {};
    std::size_t capacity = 0, position = 0, valid = 0;
    std::size_t lockedPeriod = 0, seamSamples = 2;
    double lockedOffset = 0.0;
    float lockedRpm = 0.0f, lockMix = 0.0f, lockFadeStep = 0.0f;
    bool lockRequested = false;
    float displaySpan = 0.0f, displayAmount = 0.0f;
    bool displayReady = false;
    double sampleRate = 44100.0, phase = 0.0;
    std::uint32_t rng = 0x8a7d631bu;
    float smoothing = 0, split = 0, presenceHi = 0, presenceLo = 0, bassSidePole = 0, bassSide = 0;
    float clickDecay = 0, scratchDecay = 0, crackleDecay = 0;
    float scrapeDecay = 0, scrapeEnvelope = 0, dustTailPole = 0, dustTail = 0;
    float surfacePole = 0, surfaceLow = 0;
    float rumbleLowCoefficient = 0, rumbleDcCoefficient = 0;
    float dustPulse = 0, scratchPulse = 0, cracklePulse = 0, rumbleLow = 0, rumbleDc = 0;
    float coefficient(float hz) const noexcept
    {
        return static_cast<float>(1.0 - std::exp(-6.283185307179586 * std::clamp(static_cast<double>(hz), .1, sampleRate * .45) / sampleRate));
    }
    static float safe(float x) noexcept { return std::clamp(std::isfinite(x) ? x : 0.0f, -64.0f, 64.0f); }
    float random01() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float>(rng >> 8) * (1.0f / 16777216.0f);
    }
    float read(std::size_t ch, float delay) const noexcept
    {
        delay = std::clamp(delay, 0.0f, static_cast<float>(std::min(valid, capacity - 2)));
        const auto whole = static_cast<std::size_t>(delay);
        const float fraction = delay - static_cast<float>(whole);
        const auto a = whole <= position ? position - whole : capacity - (whole - position);
        if (fraction <= 0.0f) return history[ch][a];
        const auto b = a == 0 ? capacity - 1 : a - 1;
        return history[ch][a] + fraction * (history[ch][b] - history[ch][a]);
    }
    static float soft(float x, float amount) noexcept { return x / (1.0f + amount * std::abs(x)); }
    float shape(float x, Channel& state) noexcept
    {
        state.bass += profile[bassProfile] * (x - state.bass);
        x -= state.bass;
        state.low += split * (x - state.low);
        const float high = x - state.low;
        const float g = current[groove], w = current[wear];
        const float tracing = profile[tracingProfile] * (0.6f / current[rpm])
            * (1.2f * g + 6.0f * g * g + 3.0f * w * w);
        const float rough = soft(high, tracing);
        // Worn grooves increasingly mistrack high-frequency transients.
        // This signal-dependent term is silent for zero input, unlike surface noise.
        const float slope = std::clamp((high - state.previousHigh) * static_cast<float>(sampleRate / 48000.0), -2.0f, 2.0f);
        state.previousHigh = high;
        const float mistrack = w * w * profile[tracingProfile];
        const float rasp = soft(high + .8f * slope, 1.5f) - soft(high, 1.5f);
        x = state.low + rough + .33f * std::min(2.5f, mistrack) * rasp;
        const float amount = profile[driveProfile] * (1.4f * current[drive] + 2.8f * current[drive] * current[drive]);
        x = soft(x, amount);
        state.trackingLow += profile[trackingProfile] * (x - state.trackingLow);
        state.trackingLow2 += profile[trackingProfile] * (state.trackingLow - state.trackingLow2);
        x = state.trackingLow + (0.25f + .75f * std::max(current[stylus], w)) * (state.trackingLow2 - state.trackingLow);
        state.presenceHigh += presenceHi * (x - state.presenceHigh);
        state.presenceLow += presenceLo * (x - state.presenceLow);
        return x + profile[presenceProfile] * (state.presenceHigh - state.presenceLow);
    }
};
}
