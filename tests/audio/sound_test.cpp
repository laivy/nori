#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <vector>

#include <nori/asset.hpp>
#include <nori/resource.hpp>

#include "audio_test_helpers.hpp"

namespace
{
class sound_test : public audio_test_base
{
};

TEST_F(sound_test, creates_sounds_from_pcm_mp3_and_flac_resources)
{
    const nori::resource::audio pcm16_mono{make_silent_audio(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    const auto s16_sound{nori::audio::create_sound(pcm16_mono, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(s16_sound) << nori::audio::to_string(s16_sound.error());
    const nori::audio::sound_info s16_info{nori::audio::info(s16_sound->get())};
    EXPECT_EQ(s16_info.format, nori::audio::sample_format::pcm_s16);
    EXPECT_EQ(s16_info.sample_rate, 48000u);
    EXPECT_EQ(s16_info.channels, 1u);
    EXPECT_EQ(s16_info.frame_count, 2400u);
    EXPECT_DOUBLE_EQ(s16_info.duration_seconds, 0.05);

    const nori::resource::audio f32_stereo{make_silent_audio(nori::resource::audio_format::pcm_f32, 44100, 2, 4410)};
    const auto f32_sound{nori::audio::create_sound(f32_stereo, nori::audio::sound_load_mode::decode)};
    ASSERT_TRUE(f32_sound) << nori::audio::to_string(f32_sound.error());
    const nori::audio::sound_info f32_info{nori::audio::info(f32_sound->get())};
    EXPECT_EQ(f32_info.format, nori::audio::sample_format::pcm_f32);
    EXPECT_EQ(f32_info.sample_rate, 44100u);
    EXPECT_EQ(f32_info.channels, 2u);
    EXPECT_EQ(f32_info.frame_count, 4410u);
    EXPECT_DOUBLE_EQ(f32_info.duration_seconds, 0.1);

    const std::vector<std::byte> mp3{nori_test::make_silent_mp3(4)};
    const nori::resource::audio mp3_res{.format = nori::resource::audio_format::mp3, .sample_rate = 48000, .channels = 1, .frame_count = 4608, .data = mp3};
    const auto mp3_decoded{nori::audio::create_sound(mp3_res, nori::audio::sound_load_mode::decode)};
    ASSERT_TRUE(mp3_decoded) << nori::audio::to_string(mp3_decoded.error());
    EXPECT_EQ(nori::audio::info(mp3_decoded->get()).format, nori::audio::sample_format::pcm_f32);
    EXPECT_GT(nori::audio::info(mp3_decoded->get()).frame_count, 0u);

    const auto mp3_stream{nori::audio::create_sound(mp3_res, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(mp3_stream) << nori::audio::to_string(mp3_stream.error());
    EXPECT_GT(nori::audio::info(mp3_stream->get()).frame_count, 0u);

    const std::vector<std::byte> flac{nori_test::make_silent_flac(2, 48000, 4800)};
    const nori::resource::audio flac_res{.format = nori::resource::audio_format::flac, .sample_rate = 48000, .channels = 2, .frame_count = 4800, .data = flac};
    const auto flac_decoded{nori::audio::create_sound(flac_res, nori::audio::sound_load_mode::decode)};
    ASSERT_TRUE(flac_decoded) << nori::audio::to_string(flac_decoded.error());
    EXPECT_EQ(nori::audio::info(flac_decoded->get()).format, nori::audio::sample_format::pcm_f32);
    EXPECT_EQ(nori::audio::info(flac_decoded->get()).frame_count, 4800u);

    const auto flac_stream{nori::audio::create_sound(flac_res, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(flac_stream) << nori::audio::to_string(flac_stream.error());
    EXPECT_EQ(nori::audio::info(flac_stream->get()).channels, 2u);
    EXPECT_EQ(nori::audio::info(flac_stream->get()).frame_count, 4800u);
}

TEST_F(sound_test, loads_cooked_audio_after_resource_round_trip)
{
    const std::chrono::steady_clock::rep stamp{std::chrono::steady_clock::now().time_since_epoch().count()};
    const std::filesystem::path dir{std::filesystem::temp_directory_path() / ("nori-audio-resource-roundtrip-" + std::to_string(stamp))};

    struct cleanup_guard
    {
        ~cleanup_guard()
        {
            if (resource_initialized)
            {
                nori::resource::shutdown();
            }
            std::error_code remove_ec;
            std::filesystem::remove_all(directory, remove_ec);
        }

        std::filesystem::path directory;
        bool resource_initialized;
    };

    cleanup_guard guard{dir, false};
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    ASSERT_TRUE(std::filesystem::create_directories(dir));

    const std::filesystem::path flac_path{dir / "music.flac"};
    {
        const std::vector<std::byte> flac{nori_test::make_silent_flac(2, 48000, 2400)};
        std::ofstream out{flac_path, std::ios::binary};
        out.write(reinterpret_cast<const char*>(flac.data()), static_cast<std::streamsize>(flac.size()));
    }

    const auto cooked{nori::asset::cook_audio(flac_path)};
    ASSERT_TRUE(cooked) << cooked.error().diagnostics;

    ASSERT_TRUE(nori::resource::initialize(dir));
    guard.resource_initialized = true;
    const nori::resource::handle root{nori::resource::create_root()};
    ASSERT_TRUE(nori::resource::create(root, "music", *cooked));
    const std::filesystem::path nori_path{dir / "bundle.nori"};
    ASSERT_TRUE(nori::resource::save_as(root, nori_path));
    nori::resource::shutdown();
    guard.resource_initialized = false;

    ASSERT_TRUE(nori::resource::initialize(dir));
    guard.resource_initialized = true;
    const auto loaded{nori::resource::get<nori::resource::audio_view>(nori::resource::path{nori_path} / nori::resource::path{"music"})};
    ASSERT_TRUE(loaded);
    const auto sound{nori::audio::create_sound(*loaded, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(sound) << nori::audio::to_string(sound.error());
    EXPECT_EQ(nori::audio::info(sound->get()).channels, 2u);
    EXPECT_EQ(nori::audio::info(sound->get()).frame_count, 2400u);
}

TEST_F(sound_test, rejects_invalid_resource_audio_views)
{
    const std::vector<std::byte> empty_data;
    const std::array<std::byte, 3> unaligned_data{};
    const std::vector<std::byte> valid_pcm{nori_test::make_silent_pcm_bytes(2, 1, 64)};
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 1, .frame_count = 64, .data = empty_data}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 2, .frame_count = 1, .data = unaligned_data}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 0, .frame_count = 64, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 3, .frame_count = 64, .data = valid_pcm}).error(), nori::audio::error_code::unsupported);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 999, .channels = 1, .frame_count = 64, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 200001, .channels = 1, .frame_count = 64, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 1, .frame_count = 64, .data = valid_pcm}, nori::audio::sound_load_mode{99}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 1, .frame_count = 32, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::pcm_s16, .sample_rate = 48000, .channels = 1, .frame_count = 0, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format{99}, .sample_rate = 48000, .channels = 1, .frame_count = 64, .data = valid_pcm}).error(), nori::audio::error_code::invalid_argument);

    const std::vector<std::byte> garbage(32, std::byte{0x5A});
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::flac, .sample_rate = 48000, .channels = 1, .frame_count = 64, .data = garbage}).error(), nori::audio::error_code::invalid_audio_data);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::mp3, .sample_rate = 48000, .channels = 1, .frame_count = 64, .data = garbage}, nori::audio::sound_load_mode::stream).error(), nori::audio::error_code::invalid_audio_data);

    const std::vector<std::byte> flac{nori_test::make_silent_flac(1, 48000, 2400)};
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::flac, .sample_rate = 44100, .channels = 1, .frame_count = 2400, .data = flac}).error(), nori::audio::error_code::invalid_audio_data);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::flac, .sample_rate = 48000, .channels = 2, .frame_count = 2400, .data = flac}).error(), nori::audio::error_code::invalid_audio_data);
    EXPECT_EQ(nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::mp3, .sample_rate = 48000, .channels = 1, .frame_count = 2400, .data = flac}).error(), nori::audio::error_code::invalid_audio_data);
}
} // namespace
