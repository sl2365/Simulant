#pragma once

#include <array>
#include <cstddef>

namespace simulantfx::modules
{
// Display order and stable identities; the serial audio order is independent.
enum class Id : std::size_t
{
    tape, vinyl, vhs, motion, wear, noise, digital, tone,
    dynamics, space, echo, playback, transport, routing, count
};

struct Info
{
    const char* name;
    const char* powerParameter;
    const char* description;
};

inline constexpr std::size_t count = static_cast<std::size_t>(Id::count);
inline constexpr std::array<Info, count> info {{
    { "TAPE", "tapeEnabled", "Magnetic tape saturation and recording-machine characteristics." },
    { "VINYL", "vinylEnabled", "Record groove, stylus and rotating surface characteristics." },
    { "VHS", "vhsEnabled", "Videotape audio colour, tracking and head-switching artefacts." },
    { "MOTION", "motionEnabled", "Mechanical pitch instability, wow, flutter and drift." },
    { "WEAR", "wearEnabled", "Media ageing, dropouts and recording surface damage." },
    { "NOISE", "noiseEnabled", "Hiss, hum, static, crackle and electrical interference." },
    { "DIGITAL", "digitalEnabled", "Quantisation, sample-rate reduction and digital degradation." },
    { "TONE", "toneEnabled", "Frequency shaping and recording or playback tonal profiles." },
    { "DYNAMICS", "dynamicsEnabled", "Tape and vintage sampler compression and transient shaping." },
    { "SPACE", "spaceEnabled", "Vintage ambience, reverberation and stereo space." },
    { "ECHO", "echoEnabled", "Multi-head tape echoes, feedback degradation and flanging." },
    { "PLAYBACK", "creativeEnabled", "Buffered variable-speed, reverse, scratch, stretch and repeated playback." },
    { "TAPESTOP", "transportEnabled", "Tape stopping and starting with shaped speed transitions." },
    { "ROUTING", nullptr, "Choose serial or parallel processing, individual outputs and per-effect sidechain behaviour." }
}};

inline constexpr std::size_t index(Id id) noexcept
{
    return static_cast<std::size_t>(id);
}
}
