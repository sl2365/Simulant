#pragma once
#include "SimulantMediaCommon.h"
#include <vector>

namespace simulantfx::motion
{
enum Control : std::size_t { wow, wowRate, flutter, flutterRate, drift, driftRate, flux, fluxRate, stereo, shape, chorus, chorusRate, output, blend, profile, scrapeFlutter, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "motion_wow", "WOW", "Motion Wow", "Slow cyclic playback timing variation.", 0, 100, 1, 15, "%" },
    { "motion_wowRate", "W RATE", "Motion Wow Rate", "Frequency of cyclic wow.", 0.1f, 3, 0.1f, 0.5f, "Hz" },
    { "motion_flutter", "FLUTTER", "Motion Flutter", "Fast cyclic playback timing variation.", 0, 100, 1, 10, "%" },
    { "motion_flutterRate", "F RATE", "Motion Flutter Rate", "Frequency of flutter.", 2, 20, 0.1f, 6.5f, "Hz" },
    { "motion_drift", "DRIFT", "Motion Drift", "Slow irregular playback timing changes.", 0, 100, 1, 5, "%" },
    { "motion_driftRate", "D RATE", "Motion Drift Rate", "Rate of slow random timing changes.", 0.1f, 2, 0.1f, 0.3f, "Hz" },
    { "motion_flux", "FLUX", "Motion Flux", "Irregular faster mechanical timing fluctuations.", 0, 100, 1, 0, "%" },
    { "motion_fluxRate", "X RATE", "Motion Flux Rate", "Rate of random flux fluctuations.", 0.5f, 12, 0.1f, 3, "Hz" },
    { "motion_stereo", "STEREO", "Motion Stereo", "Increase left/right modulation phase and random variation differences.", 0, 100, 1, 0, "%" },
    { "motion_shape", "SHAPE", "Motion Shape", "Morph cyclic motion from sine to triangle.", 0, 100, 1, 0, "%" },
    { "motion_chorus", "CHORUS", "Motion Chorus", "Blend a second modulated playback head for chorus.", 0, 100, 1, 0, "%" },
    { "motion_chorusRate", "C RATE", "Motion Chorus Rate", "Rate of the second playback head modulation.", 0.1f, 5, 0.1f, 0.8f, "Hz" },
    { "motion_output", "GAIN", "Motion Gain", "Trim the locally processed signal before blend.", -18, 18, 0.1f, 0, "dB" },
    { "motion_blend", "BLEND", "Motion Blend", "Blend incoming audio with the locally processed signal.", 0, 100, 1, 100, "%" },
    { "motion_profile", "PROFILE", "Motion Profile", "Select the mechanical playback motion characteristics.", 0, 5, 1, 0, "" },
    { "motion_scrapeFlutter", "SCR FLUT", "Motion Scrape Flutter", "Add fast mechanical pitch vibration from tape or head contact.", 0, 100, 1, 0, "%" }
}};
inline constexpr std::array<const char*, 6> profileNames { "Neutral", "Reel", "Cassette", "Turntable", "VHS", "Worn" };
// Depth multipliers, periodic harmonic content and scrape-flutter frequency.
// The neutral profile retains the original motion at modest settings.
inline constexpr std::array<std::array<float, 6>, 6> profiles {{
    {{1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 38.0f}},
    {{1.1f, .65f, .85f, .55f, .12f, 32.0f}},
    {{.95f, 1.25f, 1.1f, 1.1f, .22f, 42.0f}},
    {{1.3f, .4f, .7f, .45f, .08f, 24.0f}},
    {{.65f, 1.3f, .9f, 1.2f, .30f, 50.0f}},
    {{1.25f, 1.3f, 1.3f, 1.3f, .40f, 45.0f}}
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }
// Causal moving playback heads. Delay is an intentional part of the effect.
class Engine final
{
public:
    void prepare(double rate)
    {
        sr = media::rate(rate);
        capacity = static_cast<std::size_t>(std::ceil(sr * .110)) + 4;
        for (auto& h : history) h.assign(capacity, 0.0f);
        smooth.prepare(sr); profileSmooth.prepare(sr);
        reset(); setControls(defaults(), true);
    }
    void reset() noexcept
    {
        position = valid = 0;
        wowPhase = flutterPhase = chorusPhase = scrapePhase = 0.0;
        slow = {}; fast = {}; rng = {};
    }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c, parameters);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == smooth.previous) return;
        smooth.previous = c; smooth.target = c;
        for (auto index : { wow, flutter, drift, flux, stereo, shape, chorus, blend, scrapeFlutter })
            smooth.target[index] = media::pct(c[index]);
        smooth.target[output] = media::gain(c[output]);
        profileSmooth.target = profiles[static_cast<std::size_t>(std::lround(c[profile]))];
        if (immediate) { smooth.current = smooth.target; profileSmooth.current = profileSmooth.target; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; }
    }
    void process(float& left, float& right, bool stereoInput) noexcept
    {
        if (!capacity) return;
        smooth.tick(); profileSmooth.tick();
        const auto& c = smooth.current;
        const auto& p = profileSmooth.current;
        // Preserve gentle lower settings; progressively extend creative upper ranges.
        const auto extension = [](float amount, float extra) noexcept {
            const float t = std::max(0.0f, (amount - .25f) / .75f);
            return 1.0f + extra * t * t;
        };
        const float wowScale = p[0] * extension(c[wow], .5f);
        const float flutterScale = p[1] * extension(c[flutter], .7f);
        const float driftScale = p[2] * extension(c[drift], .25f);
        const float fluxScale = p[3] * extension(c[flux], .35f);
        const float dryL = left, dryR = right;
        history[0][position] = media::safe(left);
        history[1][position] = media::safe(stereoInput ? right : left);
        media::advance(wowPhase, c[wowRate], sr);
        media::advance(flutterPhase, c[flutterRate], sr);
        media::advance(chorusPhase, c[chorusRate], sr);
        media::advance(scrapePhase, p[5], sr);
        slow.advance(c[driftRate], sr, rng); fast.advance(c[fluxRate], sr, rng);
        const auto playback = [&](std::size_t ch) noexcept
        {
            const double offset = ch == 0 ? 0.0 : .5 * c[stereo];
            const auto wave = [&](double phase) noexcept
            {
                phase += offset; if (phase >= 1.0) phase -= 1.0;
                const float triangle = static_cast<float>(1.0 - 4.0 * std::abs(phase - .5));
                const float primary = media::mix(media::sine(phase), triangle, c[shape]);
                return p[4] == 0.0f ? primary : media::mix(primary, media::sine(phase * 2.0), p[4]);
            };
            const float randomSlow = media::mix(slow.value(0), slow.value(ch), c[stereo]);
            const float randomFast = media::mix(fast.value(0), fast.value(ch), c[stereo]);
            float delay = .008f * c[wow] * (1.0f + wave(wowPhase)) * wowScale
                + .0007f * c[flutter] * (1.0f + wave(flutterPhase)) * flutterScale
                + .008f * c[drift] * (1.0f + randomSlow) * driftScale
                + .003f * c[flux] * (1.0f + randomFast) * fluxScale;
            if (c[scrapeFlutter] > 0.0f)
                delay += .00024f * c[scrapeFlutter] * (1.0f + media::sine(scrapePhase + offset));
            const float main = read(ch, delay);
            if (c[chorus] <= 1.0e-6f) return main;
            const float head = read(ch, delay + .012f + .006f * wave(chorusPhase));
            return media::mix(main, head, .5f * c[chorus]);
        };
        const float wetL = playback(0), wetR = stereoInput ? playback(1) : wetL;
        left = media::mix(dryL, wetL * c[output], c[blend]);
        right = stereoInput ? media::mix(dryR, wetR * c[output], c[blend]) : left;
        if (++position == capacity) position = 0;
        if (valid < capacity - 2) ++valid;
    }
private:
    struct RandomWave
    {
        double phase = 0;
        std::array<float, 2> from {}, to {};
        void advance(float hz, double sr, media::Random& rng) noexcept
        {
            phase += hz / sr;
            if (phase >= 1.0) { phase -= 1.0; from = to; for (auto& v : to) v = rng.bipolar(); }
        }
        float value(std::size_t ch) const noexcept
        {
            const float t = static_cast<float>(phase);
            return media::mix(from[ch], to[ch], t*t*(3.0f-2.0f*t));
        }
    };
    float read(std::size_t ch, float seconds) const noexcept
    {
        const float delay = std::clamp(seconds * static_cast<float>(sr), 0.0f, static_cast<float>(valid));
        const auto whole = static_cast<std::size_t>(delay);
        const auto a = whole <= position ? position - whole : capacity - (whole - position);
        const float fraction = delay - static_cast<float>(whole);
        if (fraction <= 0.0f) return history[ch][a];
        const auto b = a == 0 ? capacity - 1 : a - 1;
        return media::mix(history[ch][a], history[ch][b], fraction);
    }
    double sr = 44100.0, wowPhase = 0, flutterPhase = 0, chorusPhase = 0, scrapePhase = 0;
    std::size_t capacity = 0, position = 0, valid = 0;
    std::array<std::vector<float>, 2> history;
    media::Smooth<count> smooth;
    media::Smooth<6> profileSmooth;
    RandomWave slow, fast;
    media::Random rng;
};
}
