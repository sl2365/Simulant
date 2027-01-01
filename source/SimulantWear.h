#pragma once
#include "SimulantMediaCommon.h"

namespace simulantfx::wear
{
enum Control : std::size_t { rate, depth, length, recovery, oxide, age, damage, sensitivity, scrape, flake, spread, tone, output, blend, profile, cluster, count };
inline constexpr std::array<media::Parameter, count> parameters {{
    { "wear_rate", "RATE", "Wear Dropout Rate", "Average number of dropout events per second.", 0, 20, 0.1f, 2, "Hz" },
    { "wear_depth", "DEPTH", "Wear Dropout Depth", "Attenuation during dropout events.", 0, 100, 1, 30, "%" },
    { "wear_length", "LENGTH", "Wear Dropout Length", "Typical duration of individual dropout events.", 2, 250, 1, 25, "ms" },
    { "wear_recovery", "RECOVER", "Wear Recovery", "Recovery time after dropout events.", 2, 250, 1, 35, "ms" },
    { "wear_oxide", "OXIDE", "Wear Oxide Loss", "Irregular loss of treble from damaged magnetic coating.", 0, 100, 1, 10, "%" },
    { "wear_age", "AGE", "Wear Age", "Progressive bandwidth loss from ageing media.", 0, 100, 1, 10, "%" },
    { "wear_damage", "DAMAGE", "Wear Damage", "Distort transients as they strike damaged media.", 0, 100, 1, 0, "%" },
    { "wear_sensitivity", "SENS", "Wear Sensitivity", "Sensitivity of transient damage to signal changes.", 0, 100, 1, 50, "%" },
    { "wear_scrape", "SCRAPE", "Wear Scrape", "Signal-dependent rough scraping noise.", 0, 100, 1, 0, "%" },
    { "wear_flake", "FLAKE", "Wear Flake", "Add short impulsive defects as coating flakes away.", 0, 100, 1, 0, "%" },
    { "wear_spread", "SPREAD", "Wear Spread", "Blend correlated damage toward independent channel damage.", 0, 100, 1, 0, "%" },
    { "wear_tone", "TONE", "Wear Defect Tone", "Low-pass frequency of scrape and flake noise.", 300, 12000, 10, 4500, "Hz" },
    { "wear_output", "GAIN", "Wear Gain", "Trim the locally processed signal before blend.", -18, 18, 0.1f, 0, "dB" },
    { "wear_blend", "BLEND", "Wear Blend", "Blend incoming audio with the locally processed signal.", 0, 100, 1, 100, "%" },
    { "wear_profile", "PROFILE", "Wear Profile", "Select the underlying physical damage characteristics without changing the other control settings.", 0, 5, 1, 0, "" },
    { "wear_cluster", "CLUSTER", "Wear Cluster", "Probability of repeated dropouts in short groups of damaged media.", 0, 100, 1, 0, "%" }
}};
inline constexpr std::array<const char*, 6> profileNames {{ "Neutral", "Oxide", "Creased", "Splice", "Aged", "Worn" }};
// Relative rate, duration, depth, recovery, oxide, age, transient damage and defect strength.
struct Profile { float rate, length, depth, recovery, oxide, age, damage, defects; };
inline constexpr std::array<Profile, 6> profiles {{
    {1, 1, 1, 1, 1, 1, 1, 1},
    {1.5f, .8f, 1.1f, 1.3f, 4.0f, 1.6f, 1.2f, 1.5f},
    {2.1f, 2.5f, 1.8f, .65f, 1.7f, .65f, 1.7f, 1.1f},
    {.55f, .35f, 2.7f, .4f, .5f, .4f, 1.4f, 1.3f},
    {.75f, 1.4f, .65f, 2.0f, 2.1f, 4.5f, .8f, .7f},
    {2.6f, 1.6f, 2.0f, 1.5f, 3.1f, 3.0f, 2.0f, 1.8f}
}};
using Controls = std::array<float, count>;
inline Controls defaults() noexcept { return media::defaults(parameters); }
// Shared and independent wear events, with smoothed loss and recovery.
class Engine final
{
public:
    void prepare(double rateHz) noexcept
    {
        sr = media::rate(rateHz); smooth.prepare(sr);
        fast = media::timePole(sr, 1.5f); slow = media::timePole(sr, 60.0f);
        oxidePole = media::pole(sr, 1800.0f); scrapePole = media::pole(sr, 400.0f);
        flakeDecay = 1.0f - media::timePole(sr, 2.0f);
        reset(); setControls(defaults(), true);
    }
    void reset() noexcept { channels = {}; events = {}; rng = {}; }
    void setControls(Controls c, bool immediate = false, const std::array<bool,count>& hard = {}) noexcept
    {
        media::sanitise(c, parameters);
        if(!immediate && !std::any_of(hard.begin(),hard.end(),[](bool h){return h;}) && c == smooth.previous) return;
        smooth.previous = c; smooth.target = c;
        for (auto index : { depth, oxide, age, damage, sensitivity, scrape, flake, spread, blend }) smooth.target[index] = media::pct(c[index]);
        const auto& p = profiles[static_cast<std::size_t>(std::clamp(static_cast<int>(std::lround(c[profile])), 0, 5))];
        smooth.target[rate] = std::min(40.0f, c[rate] * p.rate);
        smooth.target[length] = std::min(350.0f, c[length] * p.length);
        smooth.target[depth] = std::min(1.0f, smooth.target[depth] * p.depth);
        smooth.target[recovery] = media::timePole(sr, std::clamp(c[recovery] * p.recovery, 2.0f, 350.0f));
        for (auto index : { oxide, age, damage, scrape, flake })
        {
            const float factor = index == oxide ? p.oxide : index == age ? p.age : index == damage ? p.damage : p.defects;
            smooth.target[index] = std::min(1.0f, smooth.target[index] * factor);
        }
        smooth.target[cluster] = media::pct(c[cluster]);
        smooth.target[tone] = media::pole(sr, c[tone]);
        targetAgePole = media::pole(sr, 20000.0f * std::pow(.045f, smooth.target[age]));
        smooth.target[output] = media::gain(c[output]);
        if (immediate) { smooth.current = smooth.target; agePole = targetAgePole; }
        else { for(std::size_t i=0;i<hard.size();++i) if(hard[i]) smooth.current[i]=smooth.target[i]; if(hard[age]) agePole=targetAgePole; }
    }
    // Maximum actual wet-path dropout depth across the active channels.
    float displayDropout(bool stereoInput) const noexcept
    {
        const auto& c = smooth.current;
        const float other = stereoInput ? media::mix(events[0].loss, events[1].loss, c[spread]) : events[0].loss;
        return c[depth] * std::max(events[0].loss, other);
    }
    void process(float& left, float& right, bool stereoInput) noexcept
    {
        smooth.tick(); const auto& c = smooth.current;
        agePole += smooth.coefficient * (targetAgePole - agePole);
        const float dryL = left, dryR = right;
        const auto update = [&](Event& e) noexcept
        {
            const auto startDropout = [&]() noexcept
            {
                e.remaining = static_cast<int>(sr * .001 * c[length] * (.5f + rng.unit()));
            };
            if (c[cluster] <= .0001f || c[rate] <= .0001f) { e.gap = 0; e.repeats = 0; }
            if (e.remaining > 0)
            {
                --e.remaining;
                if (e.remaining == 0 && c[cluster] > .0001f && c[rate] > .0001f
                    && e.repeats < 3 && rng.unit() < .85f * c[cluster])
                    e.gap = std::max(1, static_cast<int>(sr * (.012 + .065 * rng.unit())));
            }
            else if (e.gap > 0)
            {
                if (--e.gap == 0) { ++e.repeats; startDropout(); }
            }
            else if (rng.unit() < c[rate] / static_cast<float>(sr))
            {
                e.repeats = 0; startDropout();
            }
            const float target = e.remaining > 0 ? 1.0f : 0.0f;
            e.loss += (target > e.loss ? fast : c[recovery]) * (target - e.loss);
            if (e.oxideRemaining <= 0)
            {
                e.oxideTarget = rng.bipolar();
                e.oxideRemaining = static_cast<int>(sr * (.12 + .65 * rng.unit()));
            }
            --e.oxideRemaining;
            e.irregular += slow * (e.oxideTarget - e.irregular);
        };
        update(events[0]); if (stereoInput) update(events[1]);
        const auto playback = [&](std::size_t ch, float dry) noexcept
        {
            auto& s = channels[ch];
            const float x = media::safe(dry), level = std::abs(x);
            const float loss = media::mix(events[0].loss, events[ch].loss, c[spread]);
            const float irregular = media::mix(events[0].irregular, events[ch].irregular, c[spread]);
            s.envFast += fast * (level - s.envFast); s.envSlow += slow * (level - s.envSlow);
            const float transient = std::clamp((s.envFast - s.envSlow) * (2.0f + 18.0f * c[sensitivity]), 0.0f, 1.0f);
            float wet = x / (1.0f + (5.0f + 5.0f * c[damage]) * c[damage] * transient * level);
            s.oxideLp += oxidePole * (wet - s.oxideLp);
            const float oxideLoss = c[oxide] * std::clamp(.18f + .5f * loss + 2.0f * std::abs(irregular), 0.0f, 1.0f);
            wet = media::mix(wet, s.oxideLp, oxideLoss);
            s.ageLp += agePole * (wet - s.ageLp);
            // Age=0 should be transparent rather than an unavoidable low-pass.
            wet = media::mix(wet, s.ageLp, c[age]);
            wet *= 1.0f - c[depth] * loss;
            const float white = rng.bipolar(); s.scrapeLp += scrapePole * (white - s.scrapeLp);
            if (rng.unit() < c[flake] * 18.0f / static_cast<float>(sr)) s.flakePulse = rng.bipolar();
            s.flakePulse *= flakeDecay;
            const float defect = (.12f + .10f * c[scrape]) * c[scrape] * std::min(1.0f, s.envFast * 3.0f) * (white - s.scrapeLp)
                + (.22f + .12f * c[flake]) * c[flake] * s.flakePulse;
            s.noiseLp += c[tone] * (defect - s.noiseLp);
            return wet + s.noiseLp;
        };
        const float wetL = playback(0, dryL), wetR = stereoInput ? playback(1, dryR) : wetL;
        left = media::mix(dryL, wetL * c[output], c[blend]);
        right = stereoInput ? media::mix(dryR, wetR * c[output], c[blend]) : left;
    }
private:
    struct Event { int remaining = 0, oxideRemaining = 0, gap = 0, repeats = 0; float loss = 0, irregular = 0, oxideTarget = 0; };
    struct Channel { float envFast = 0, envSlow = 0, oxideLp = 0, ageLp = 0, scrapeLp = 0, flakePulse = 0, noiseLp = 0; };
    std::array<Event, 2> events {};
    std::array<Channel, 2> channels {};
    media::Smooth<count> smooth;
    media::Random rng;
    double sr = 44100;
    float agePole = 0, targetAgePole = 0;
    float fast = 0, slow = 0, oxidePole = 0, scrapePole = 0, flakeDecay = 0;
};
}
