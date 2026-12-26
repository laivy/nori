#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <nori/audio.hpp>
#include <nori/resource/audio.hpp>

#include "../asset/audio_test_helpers.hpp"

namespace
{
class audio_test_base : public testing::Test
{
protected:
    void SetUp() override
    {
        if (const auto res{nori::audio::initialize()}; !res)
        {
            if (res.error() == nori::audio::error_code::device_unavailable)
            {
                GTEST_SKIP() << "audio device unavailable";
            }
            ASSERT_TRUE(res) << nori::audio::to_string(res.error());
        }
    }

    void TearDown() override
    {
        nori::audio::shutdown();
    }
};

inline nori::resource::audio make_silent_audio(nori::resource::audio_format format, std::uint32_t sample_rate, std::uint16_t channels, std::uint64_t frames)
{
    const std::uint16_t bytes_per_sample{format == nori::resource::audio_format::pcm_s16 ? std::uint16_t{2} : std::uint16_t{4}};
    return nori::resource::audio{
        .format = format,
        .sample_rate = sample_rate,
        .channels = channels,
        .frame_count = frames,
        .data = nori_test::make_silent_pcm_bytes(bytes_per_sample, channels, static_cast<std::size_t>(frames))
    };
}

inline nori::audio::result<nori::audio::unique_sound_handle> create_silent_sound(nori::resource::audio_format format, std::uint32_t sample_rate, std::uint16_t channels, std::uint64_t frames)
{
    const nori::resource::audio clip{make_silent_audio(format, sample_rate, channels, frames)};
    return nori::audio::create_sound(clip);
}
} // namespace
