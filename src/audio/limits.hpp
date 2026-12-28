#pragma once
#include <cstddef>
#include <cstdint>

#include <nori/audio/sound.hpp>

namespace nori::audio
{
constexpr std::uint16_t bytes_per_sample(sample_format format)
{
    switch (format)
    {
    case sample_format::pcm_s16:
    {
        return 2;
    }
    case sample_format::pcm_f32:
    {
        return 4;
    }
    default:
        return 0;
    }
}

inline constexpr std::size_t max_sound_data_bytes{std::size_t{1} << 31};
} // namespace nori::audio
