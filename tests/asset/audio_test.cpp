#include <cstddef>
#include <filesystem>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include <nori/asset.hpp>

#include "asset_test_helpers.hpp"
#include "audio_test_helpers.hpp"

namespace
{
class audio_test : public nori_test::asset_test_base
{
protected:
    std::filesystem::path write_audio(const char* name, std::span<const std::byte> bytes) const
    {
        const std::filesystem::path file{directory_ / name};
        nori_test::write_bytes(file, bytes);
        return file;
    }
};

TEST_F(audio_test, cooks_wav_variants_to_native_pcm_by_default)
{
    const std::vector<std::byte> pcm16_mono{nori_test::make_silent_pcm_bytes(2, 1, 1000)};
    const std::filesystem::path wav16_file{write_audio("mono16.wav", nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 48000, 16), pcm16_mono))};
    const auto cooked16{nori::asset::cook_audio(wav16_file)};
    ASSERT_TRUE(cooked16) << cooked16.error().diagnostics;
    EXPECT_EQ(cooked16->format, nori::resource::audio_format::pcm_s16);
    EXPECT_EQ(cooked16->sample_rate, 48000u);
    EXPECT_EQ(cooked16->channels, 1u);
    EXPECT_EQ(cooked16->frame_count, 1000u);
    EXPECT_EQ(cooked16->data.size(), pcm16_mono.size());

    const std::vector<std::byte> pcm16_stereo{nori_test::make_silent_pcm_bytes(2, 2, 500)};
    const std::filesystem::path wav_junk{write_audio("junk.wav", nori_test::make_wav(nori_test::make_fmt_payload(1, 2, 44100, 16), pcm16_stereo, true))};
    const auto cooked_junk{nori::asset::cook_audio(wav_junk)};
    ASSERT_TRUE(cooked_junk) << cooked_junk.error().diagnostics;
    EXPECT_EQ(cooked_junk->format, nori::resource::audio_format::pcm_s16);
    EXPECT_EQ(cooked_junk->sample_rate, 44100u);
    EXPECT_EQ(cooked_junk->channels, 2u);
    EXPECT_EQ(cooked_junk->frame_count, 500u);

    const std::vector<std::byte> f32_stereo{nori_test::make_silent_pcm_bytes(4, 2, 256)};
    const std::filesystem::path wav_f32{write_audio("stereo_f32.wav", nori_test::make_wav(nori_test::make_fmt_payload(3, 2, 48000, 32), f32_stereo))};
    const auto cooked_f32{nori::asset::cook_audio(wav_f32)};
    ASSERT_TRUE(cooked_f32) << cooked_f32.error().diagnostics;
    EXPECT_EQ(cooked_f32->format, nori::resource::audio_format::pcm_f32);
    EXPECT_EQ(cooked_f32->frame_count, 256u);
    EXPECT_EQ(cooked_f32->data.size(), f32_stereo.size());

    const std::filesystem::path wav_ext{write_audio("ext_f32.wav", nori_test::make_wav(nori_test::make_extensible_fmt_payload(2, 48000, 32, 32, 3), f32_stereo))};
    const auto cooked_ext{nori::asset::cook_audio(wav_ext)};
    ASSERT_TRUE(cooked_ext) << cooked_ext.error().diagnostics;
    EXPECT_EQ(cooked_ext->format, nori::resource::audio_format::pcm_f32);
    EXPECT_EQ(cooked_ext->frame_count, 256u);
}

TEST_F(audio_test, preserves_compressed_mp3_and_flac_by_default)
{
    const std::vector<std::byte> mp3{nori_test::make_silent_mp3(4)};
    const std::filesystem::path mp3_file{write_audio("bgm.mp3", mp3)};
    const auto cooked_mp3{nori::asset::cook_audio(mp3_file)};
    ASSERT_TRUE(cooked_mp3) << cooked_mp3.error().diagnostics;
    EXPECT_EQ(cooked_mp3->format, nori::resource::audio_format::mp3);
    EXPECT_EQ(cooked_mp3->sample_rate, 48000u);
    EXPECT_EQ(cooked_mp3->channels, 1u);
    EXPECT_GT(cooked_mp3->frame_count, 0u);
    EXPECT_EQ(cooked_mp3->data, mp3);

    std::vector<std::byte> id3_mp3{
        std::byte{'I'}, std::byte{'D'}, std::byte{'3'},
        std::byte{0x03}, std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00}
    };
    id3_mp3.insert(id3_mp3.end(), mp3.begin(), mp3.end());
    const std::filesystem::path id3_mp3_file{write_audio("tagged.mp3", id3_mp3)};
    const auto cooked_id3_mp3{nori::asset::cook_audio(id3_mp3_file)};
    ASSERT_TRUE(cooked_id3_mp3) << cooked_id3_mp3.error().diagnostics;
    EXPECT_EQ(cooked_id3_mp3->format, nori::resource::audio_format::mp3);
    EXPECT_EQ(cooked_id3_mp3->sample_rate, 48000u);
    EXPECT_EQ(cooked_id3_mp3->channels, 1u);
    EXPECT_GT(cooked_id3_mp3->frame_count, 0u);
    EXPECT_EQ(cooked_id3_mp3->data, id3_mp3);

    const std::vector<std::byte> flac{nori_test::make_silent_flac(2, 48000, 2400)};
    const std::filesystem::path flac_file{write_audio("bgm.flac", flac)};
    const auto cooked_flac{nori::asset::cook_audio(flac_file)};
    ASSERT_TRUE(cooked_flac) << cooked_flac.error().diagnostics;
    EXPECT_EQ(cooked_flac->format, nori::resource::audio_format::flac);
    EXPECT_EQ(cooked_flac->sample_rate, 48000u);
    EXPECT_EQ(cooked_flac->channels, 2u);
    EXPECT_EQ(cooked_flac->frame_count, 2400u);
    EXPECT_EQ(cooked_flac->data, flac);
}

TEST_F(audio_test, converts_formats_to_explicit_pcm)
{
    const std::filesystem::path mp3_file{write_audio("sfx.mp3", nori_test::make_silent_mp3(4))};
    const auto mp3_s16{nori::asset::cook_audio(mp3_file, nori::resource::audio_format::pcm_s16)};
    ASSERT_TRUE(mp3_s16) << mp3_s16.error().diagnostics;
    EXPECT_EQ(mp3_s16->format, nori::resource::audio_format::pcm_s16);
    EXPECT_EQ(mp3_s16->data.size(), mp3_s16->frame_count * mp3_s16->channels * sizeof(std::int16_t));

    const std::filesystem::path flac_file{write_audio("sfx.flac", nori_test::make_silent_flac(1, 48000, 1200))};
    const auto flac_f32{nori::asset::cook_audio(flac_file, nori::resource::audio_format::pcm_f32)};
    ASSERT_TRUE(flac_f32) << flac_f32.error().diagnostics;
    EXPECT_EQ(flac_f32->format, nori::resource::audio_format::pcm_f32);
    EXPECT_EQ(flac_f32->frame_count, 1200u);
    EXPECT_EQ(flac_f32->data.size(), 1200u * sizeof(float));

    const std::filesystem::path wav16_file{write_audio("s16.wav", nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 48000, 16), nori_test::make_silent_pcm_bytes(2, 1, 640)))};
    const auto wav_f32{nori::asset::cook_audio(wav16_file, nori::resource::audio_format::pcm_f32)};
    ASSERT_TRUE(wav_f32) << wav_f32.error().diagnostics;
    EXPECT_EQ(wav_f32->format, nori::resource::audio_format::pcm_f32);
    EXPECT_EQ(wav_f32->data.size(), 640u * sizeof(float));

    const std::filesystem::path wav_f32_file{write_audio("f32.wav", nori_test::make_wav(nori_test::make_fmt_payload(3, 2, 48000, 32), nori_test::make_silent_pcm_bytes(4, 2, 320)))};
    const auto wav_s16{nori::asset::cook_audio(wav_f32_file, nori::resource::audio_format::pcm_s16)};
    ASSERT_TRUE(wav_s16) << wav_s16.error().diagnostics;
    EXPECT_EQ(wav_s16->format, nori::resource::audio_format::pcm_s16);
    EXPECT_EQ(wav_s16->data.size(), 320u * 2u * sizeof(std::int16_t));
}

TEST_F(audio_test, rejects_invalid_and_unsupported_audio_inputs)
{
    const auto missing{nori::asset::cook_audio(directory_ / "missing.wav")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().code, nori::asset::error_code::io_failure);

    const std::filesystem::path empty_file{write_audio("empty.wav", {})};
    EXPECT_EQ(nori::asset::cook_audio(empty_file).error().code, nori::asset::error_code::invalid_format);

    const std::vector<std::byte> ogg_bytes{std::byte{'O'}, std::byte{'g'}, std::byte{'g'}, std::byte{'S'}, std::byte{0}, std::byte{2}};
    const std::filesystem::path ogg_file{write_audio("sample.ogg", ogg_bytes)};
    EXPECT_EQ(nori::asset::cook_audio(ogg_file).error().code, nori::asset::error_code::unsupported_format);

    const std::vector<std::byte> valid_wav{nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 48000, 16), nori_test::make_silent_pcm_bytes(2, 1, 640))};
    const std::filesystem::path wav_file{write_audio("valid.wav", valid_wav)};
    EXPECT_EQ(nori::asset::cook_audio(wav_file, nori::resource::audio_format::mp3).error().code, nori::asset::error_code::unsupported_format);
    EXPECT_EQ(nori::asset::cook_audio(wav_file, nori::resource::audio_format::flac).error().code, nori::asset::error_code::unsupported_format);
    EXPECT_EQ(nori::asset::cook_audio(wav_file, nori::resource::audio_format{99}).error().code, nori::asset::error_code::unsupported_format);

    std::vector<std::byte> corrupt_wav;
    nori_test::append_tag(corrupt_wav, "RIFF");
    nori_test::append_u32_le(corrupt_wav, 12);
    nori_test::append_tag(corrupt_wav, "WAVE");
    corrupt_wav.insert(corrupt_wav.end(), 8, std::byte{0xFF});
    const std::filesystem::path corrupt_wav_file{write_audio("corrupt.wav", corrupt_wav)};
    EXPECT_EQ(nori::asset::cook_audio(corrupt_wav_file).error().code, nori::asset::error_code::invalid_format);

    const std::filesystem::path mp3_file{write_audio("cross.mp3", nori_test::make_silent_mp3(4))};
    EXPECT_EQ(nori::asset::cook_audio(mp3_file, nori::resource::audio_format::flac).error().code, nori::asset::error_code::unsupported_format);

    const std::filesystem::path flac_file{write_audio("cross.flac", nori_test::make_silent_flac(1, 48000, 1200))};
    EXPECT_EQ(nori::asset::cook_audio(flac_file, nori::resource::audio_format::mp3).error().code, nori::asset::error_code::unsupported_format);

    std::vector<std::byte> truncated_flac{nori_test::make_silent_flac(1, 48000, 1200)};
    truncated_flac.resize(truncated_flac.size() - 4);
    const std::filesystem::path bad_flac{write_audio("truncated.flac", truncated_flac)};
    EXPECT_EQ(nori::asset::cook_audio(bad_flac).error().code, nori::asset::error_code::invalid_format);

    const std::vector<std::byte> quad_wav{nori_test::make_wav(nori_test::make_fmt_payload(1, 4, 48000, 16), nori_test::make_silent_pcm_bytes(2, 4, 64))};
    const std::filesystem::path quad_file{write_audio("quad.wav", quad_wav)};
    EXPECT_EQ(nori::asset::cook_audio(quad_file).error().code, nori::asset::error_code::unsupported_format);

    const std::vector<std::byte> low_rate_wav{nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 800, 16), nori_test::make_silent_pcm_bytes(2, 1, 64))};
    const std::filesystem::path low_rate_file{write_audio("low.wav", low_rate_wav)};
    EXPECT_EQ(nori::asset::cook_audio(low_rate_file).error().code, nori::asset::error_code::unsupported_format);
}
} // namespace
