#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace nori::resource
{
inline constexpr std::uint32_t min_audio_sample_rate{1000};
inline constexpr std::uint32_t max_audio_sample_rate{200000};
inline constexpr std::uint16_t max_audio_channels{2};
inline constexpr std::size_t max_audio_payload_bytes{std::size_t{1} << 31};

enum class audio_format : std::uint8_t
{
    pcm_s16,
    pcm_f32,
    mp3,
    flac
};

struct audio_view;

struct audio
{
    constexpr bool operator==(const audio&) const = default;

    constexpr operator audio_view() const&;
    constexpr operator audio_view() const&& = delete;

    audio_format format;
    std::uint32_t sample_rate;
    std::uint16_t channels;
    std::uint64_t frame_count;
    std::vector<std::byte> data;
};

struct audio_view
{
    constexpr bool operator==(const audio_view& rhs) const
    {
        return format == rhs.format &&
            sample_rate == rhs.sample_rate &&
            channels == rhs.channels &&
            frame_count == rhs.frame_count &&
            std::ranges::equal(data, rhs.data);
    }

    audio_format format;
    std::uint32_t sample_rate;
    std::uint16_t channels;
    std::uint64_t frame_count;
    std::span<const std::byte> data;
};

constexpr audio::operator audio_view() const&
{
    return audio_view{format, sample_rate, channels, frame_count, data};
}
} // namespace nori::resource
