#pragma once
#include <cstdint>

#include <nori/core/handle.hpp>

namespace nori::audio::detail
{
struct sound_tag;

class sound_deleter
{
public:
    void operator()(core::basic_handle<sound_tag> handle) const;
};
} // namespace nori::audio::detail

namespace nori::audio
{
using sound_handle = core::basic_handle<detail::sound_tag>;
using unique_sound_handle = core::unique_handle<sound_handle, detail::sound_deleter>;

enum class sample_format : std::uint8_t
{
    pcm_s16,
    pcm_f32
};

enum class sound_load_mode : std::uint8_t
{
    decode,
    stream
};

struct sound_info
{
    sample_format format;
    std::uint32_t sample_rate;
    std::uint16_t channels;
    std::uint64_t frame_count;
    double duration_seconds;
};
} // namespace nori::audio
