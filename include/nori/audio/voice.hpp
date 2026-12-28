#pragma once
#include <optional>

#include <nori/audio/bus.hpp>
#include <nori/audio/spatial.hpp>
#include <nori/core/handle.hpp>

namespace nori::audio
{
class context;
} // namespace nori::audio

namespace nori::audio::detail
{
struct voice_tag;

struct voice_deleter
{
    void operator()(core::basic_handle<voice_tag> handle) const;

    context* owner;
};
} // namespace nori::audio::detail

namespace nori::audio
{
using voice_handle = core::basic_handle<detail::voice_tag>;
using unique_voice_handle = core::unique_handle<voice_handle, detail::voice_deleter>;

inline constexpr float min_pitch{0.25f};
inline constexpr float max_pitch{4.0f};

struct one_shot_desc
{
    bus_handle bus;
    std::optional<float> volume;
    std::optional<float> pitch;
    float pan;
    std::optional<spatial_desc> spatial;
};

struct voice_desc
{
    bus_handle bus;
    std::optional<float> volume;
    std::optional<float> pitch;
    float pan;
    bool looping;
    std::optional<double> loop_start_seconds;
    std::optional<double> loop_end_seconds;
    bool paused;
    std::optional<spatial_desc> spatial;
};
} // namespace nori::audio
