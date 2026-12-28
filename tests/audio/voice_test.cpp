#include <chrono>
#include <limits>
#include <thread>
#include <vector>

#include "audio_test_helpers.hpp"

namespace
{
class voice_test : public audio_test_base
{
};

bool wait_until_finished(nori::audio::voice_handle handle, std::chrono::milliseconds timeout)
{
    const std::chrono::steady_clock::time_point deadline{std::chrono::steady_clock::now() + timeout};
    while (std::chrono::steady_clock::now() < deadline)
    {
        nori::audio::update();
        if (nori::audio::is_finished(handle))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    return nori::audio::is_finished(handle);
}

TEST_F(voice_test, manages_play_pause_resume_stop_lifecycle)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle voice{nori::audio::play(sound.get(), {.volume = 0.5f, .pitch = 1.0f})};
    ASSERT_TRUE(voice);
    EXPECT_TRUE(nori::audio::is_playing(voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(voice.get()));
    EXPECT_FALSE(nori::audio::is_finished(voice.get()));

    nori::audio::pause(voice.get());
    EXPECT_FALSE(nori::audio::is_playing(voice.get()));
    EXPECT_TRUE(nori::audio::is_paused(voice.get()));
    EXPECT_FALSE(nori::audio::is_finished(voice.get()));

    nori::audio::resume(voice.get());
    EXPECT_TRUE(nori::audio::is_playing(voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(voice.get()));

    const double pos{nori::audio::playback_position_seconds(voice.get())};
    EXPECT_GE(pos, 0.0);
    EXPECT_LE(pos, 1.0);

    nori::audio::stop(voice.get());
    EXPECT_FALSE(nori::audio::is_playing(voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(voice.get()));
    EXPECT_TRUE(nori::audio::is_finished(voice.get()));
    EXPECT_DOUBLE_EQ(nori::audio::playback_position_seconds(voice.get()), 0.0);
}

TEST_F(voice_test, starts_paused_and_resumes_cleanly)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle voice{nori::audio::play(sound.get(), {.paused = true})};
    ASSERT_TRUE(voice);
    EXPECT_FALSE(nori::audio::is_playing(voice.get()));
    EXPECT_TRUE(nori::audio::is_paused(voice.get()));
    EXPECT_FALSE(nori::audio::is_finished(voice.get()));

    nori::audio::resume(voice.get());
    EXPECT_TRUE(nori::audio::is_playing(voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(voice.get()));
}

TEST_F(voice_test, exits_loop_and_finishes)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle voice{nori::audio::play(sound.get(), {.looping = true})};
    ASSERT_TRUE(voice);
    EXPECT_TRUE(nori::audio::is_playing(voice.get()));

    const std::chrono::steady_clock::time_point start_deadline{std::chrono::steady_clock::now() + std::chrono::milliseconds{500}};
    while (nori::audio::playback_position_seconds(voice.get()) == 0.0 && std::chrono::steady_clock::now() < start_deadline)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    ASSERT_GT(nori::audio::playback_position_seconds(voice.get()), 0.0);

    nori::audio::exit_loop(voice.get());
    EXPECT_TRUE(wait_until_finished(voice.get(), std::chrono::milliseconds{2000}));
}

TEST_F(voice_test, updates_volume_pitch_and_pan_for_mono_and_stereo)
{
    const nori::audio::unique_sound_handle mono_sound{create_silent_sound(nori::resource::audio_format::pcm_f32, 48000, 1, 48000)};
    ASSERT_TRUE(mono_sound);

    const nori::audio::unique_voice_handle mono_voice{nori::audio::play(mono_sound.get(), {.pan = -1.0f, .looping = true})};
    ASSERT_TRUE(mono_voice);
    nori::audio::set_volume(mono_voice.get(), 0.75f);
    nori::audio::set_pitch(mono_voice.get(), 1.5f);
    nori::audio::set_pan(mono_voice.get(), 0.0f);
    nori::audio::set_pan(mono_voice.get(), 1.0f);

    const nori::audio::unique_sound_handle stereo_sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 2, 48000)};
    ASSERT_TRUE(stereo_sound);

    const nori::audio::unique_voice_handle stereo_voice{nori::audio::play(stereo_sound.get(), {.pan = 0.5f, .looping = true})};
    ASSERT_TRUE(stereo_voice);
    nori::audio::set_volume(stereo_voice.get(), 0.25f);
    nori::audio::set_pitch(stereo_voice.get(), nori::audio::min_pitch);
    nori::audio::set_pitch(stereo_voice.get(), nori::audio::max_pitch);
    nori::audio::set_pan(stereo_voice.get(), -1.0f);
    nori::audio::set_pan(stereo_voice.get(), 0.0f);
}

TEST_F(voice_test, retains_sound_buffer_after_destroy_until_playback_ends)
{
    nori::audio::unique_sound_handle voice_sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    ASSERT_TRUE(voice_sound);

    const nori::audio::unique_voice_handle voice{nori::audio::play(voice_sound.get())};
    ASSERT_TRUE(voice);
    voice_sound.reset();

    EXPECT_TRUE(wait_until_finished(voice.get(), std::chrono::milliseconds{2000}));

    nori::audio::unique_sound_handle one_shot_sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    ASSERT_TRUE(one_shot_sound);
    ASSERT_TRUE(nori::audio::play_one_shot(one_shot_sound.get()));
    one_shot_sound.reset();

    std::this_thread::sleep_for(std::chrono::milliseconds{100});
    nori::audio::update();
}

TEST_F(voice_test, validates_play_and_one_shot_arguments)
{
    nori::audio::sound_handle stale_sound{};
    {
        const nori::audio::unique_sound_handle temp{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 64)};
        ASSERT_TRUE(temp);
        stale_sound = temp.get();
    }
    EXPECT_FALSE(nori::audio::play(stale_sound));
    EXPECT_EQ(nori::audio::play_one_shot(stale_sound).error(), nori::audio::error_code::invalid_argument);

    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 64)};
    ASSERT_TRUE(sound);

    nori::audio::bus_handle stale_bus{};
    {
        const nori::audio::unique_bus_handle temp{nori::audio::create_bus()};
        ASSERT_TRUE(temp);
        stale_bus = temp.get();
    }
    EXPECT_FALSE(nori::audio::play(sound.get(), {.bus = stale_bus}));
    EXPECT_EQ(nori::audio::play_one_shot(sound.get(), {.bus = stale_bus}).error(), nori::audio::error_code::invalid_argument);

    const float nan{std::numeric_limits<float>::quiet_NaN()};
    EXPECT_FALSE(nori::audio::play(sound.get(), {.volume = -1.0f}));
    EXPECT_EQ(nori::audio::play_one_shot(sound.get(), {.volume = nan}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_FALSE(nori::audio::play(sound.get(), {.pitch = 0.1f}));
    EXPECT_EQ(nori::audio::play_one_shot(sound.get(), {.pitch = 10.0f}).error(), nori::audio::error_code::invalid_argument);
    EXPECT_FALSE(nori::audio::play(sound.get(), {.pan = -1.5f}));
    EXPECT_EQ(nori::audio::play_one_shot(sound.get(), {.pan = nan}).error(), nori::audio::error_code::invalid_argument);
}

TEST_F(voice_test, exits_loop_when_called_immediately_or_while_paused)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle immediate{nori::audio::play(sound.get(), {.looping = true})};
    ASSERT_TRUE(immediate);
    nori::audio::exit_loop(immediate.get());
    EXPECT_TRUE(wait_until_finished(immediate.get(), std::chrono::milliseconds{2000}));

    const nori::audio::unique_voice_handle paused{nori::audio::play(sound.get(), {.looping = true, .paused = true})};
    ASSERT_TRUE(paused);
    nori::audio::exit_loop(paused.get());
    nori::audio::update();
    EXPECT_FALSE(nori::audio::is_finished(paused.get()));

    nori::audio::resume(paused.get());
    EXPECT_TRUE(wait_until_finished(paused.get(), std::chrono::milliseconds{2000}));
}

TEST_F(voice_test, rejects_double_initialize)
{
    const auto res{nori::audio::initialize()};
    ASSERT_FALSE(res);
    EXPECT_EQ(res.error(), nori::audio::error_code::backend_initialization_failed);
}

TEST_F(voice_test, plays_audio_before_and_after_reinitialization)
{
    const auto verify_playback = []()
    {
        const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
        ASSERT_TRUE(sound);
        const nori::audio::unique_bus_handle bus{nori::audio::create_bus()};
        ASSERT_TRUE(bus);
        const nori::audio::unique_voice_handle voice{nori::audio::play(sound.get(), {.bus = bus.get(), .looping = true})};
        ASSERT_TRUE(voice);
        EXPECT_TRUE(nori::audio::is_playing(voice.get()));
        ASSERT_TRUE(nori::audio::play_one_shot(sound.get()));
    };

    ASSERT_NO_FATAL_FAILURE(verify_playback());
    nori::audio::shutdown();
    ASSERT_TRUE(nori::audio::initialize());
    ASSERT_NO_FATAL_FAILURE(verify_playback());
}

TEST_F(voice_test, plays_streaming_audio_resources)
{
    const std::vector<std::byte> mp3{nori_test::make_silent_mp3(4)};
    const std::vector<std::byte> flac{nori_test::make_silent_flac(1, 48000, 2400)};

    nori::audio::unique_sound_handle mp3_stream{nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::mp3, .sample_rate = 48000, .channels = 1, .frame_count = 4608, .data = mp3}, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(mp3_stream);
    const nori::audio::unique_voice_handle v1{nori::audio::play(mp3_stream.get())};
    ASSERT_TRUE(v1);
    const nori::audio::unique_voice_handle v2{nori::audio::play(mp3_stream.get())};
    ASSERT_TRUE(v2);
    mp3_stream.reset();
    EXPECT_TRUE(wait_until_finished(v1.get(), std::chrono::milliseconds{2000}));
    EXPECT_TRUE(wait_until_finished(v2.get(), std::chrono::milliseconds{2000}));

    nori::audio::unique_sound_handle flac_stream{nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::flac, .sample_rate = 48000, .channels = 1, .frame_count = 2400, .data = flac}, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(flac_stream);
    const nori::audio::unique_voice_handle v_flac{nori::audio::play(flac_stream.get())};
    ASSERT_TRUE(v_flac);
    flac_stream.reset();
    EXPECT_TRUE(wait_until_finished(v_flac.get(), std::chrono::milliseconds{2000}));
}

TEST_F(voice_test, seeks_voice_while_paused_and_playing)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle paused{nori::audio::play(sound.get(), {.paused = true})};
    ASSERT_TRUE(paused);
    nori::audio::seek(paused.get(), 0.5);
    EXPECT_NEAR(nori::audio::playback_position_seconds(paused.get()), 0.5, 0.01);

    nori::audio::seek(paused.get(), 5.0);
    EXPECT_NEAR(nori::audio::playback_position_seconds(paused.get()), 1.0, 0.01);

    const nori::audio::unique_voice_handle active{nori::audio::play(sound.get(), {.looping = true})};
    ASSERT_TRUE(active);
    nori::audio::seek(active.get(), 0.4);
    EXPECT_GE(nori::audio::playback_position_seconds(active.get()), 0.35);
    EXPECT_LE(nori::audio::playback_position_seconds(active.get()), 0.7);
}

TEST_F(voice_test, loops_within_partial_loop_points_and_exits_cleanly)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 5760)};
    ASSERT_TRUE(sound);

    EXPECT_FALSE(nori::audio::play(sound.get(), {.looping = true, .loop_start_seconds = -0.1}));
    EXPECT_FALSE(nori::audio::play(sound.get(), {.looping = true, .loop_start_seconds = 0.2}));
    EXPECT_FALSE(nori::audio::play(sound.get(), {.looping = true, .loop_end_seconds = 0.0}));
    EXPECT_FALSE(nori::audio::play(sound.get(), {.looping = true, .loop_end_seconds = 0.2}));
    EXPECT_FALSE(nori::audio::play(sound.get(), {.looping = true, .loop_start_seconds = 0.05, .loop_end_seconds = 0.05}));

    const nori::audio::unique_voice_handle voice{nori::audio::play(sound.get(), {.looping = true, .loop_start_seconds = 0.02, .loop_end_seconds = 0.05})};
    ASSERT_TRUE(voice);

    std::this_thread::sleep_for(std::chrono::milliseconds{100});
    nori::audio::update();
    EXPECT_TRUE(nori::audio::is_playing(voice.get()));
    EXPECT_LE(nori::audio::playback_position_seconds(voice.get()), 0.055);

    nori::audio::exit_loop(voice.get());
    EXPECT_TRUE(wait_until_finished(voice.get(), std::chrono::milliseconds{2000}));
}

TEST_F(voice_test, fades_volume_and_fades_out_to_stop)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_voice_handle fade_voice{nori::audio::play(sound.get(), {.volume = 0.0f, .looping = true})};
    ASSERT_TRUE(fade_voice);
    nori::audio::fade_volume(fade_voice.get(), 1.0f, 0.05f);
    nori::audio::fade_volume(fade_voice.get(), 0.5f, 0.05f);
    EXPECT_TRUE(nori::audio::is_playing(fade_voice.get()));

    nori::audio::fade_out_and_stop(fade_voice.get(), 0.08f);
    nori::audio::fade_volume(fade_voice.get(), 0.75f, 0.02f);
    std::this_thread::sleep_for(std::chrono::milliseconds{150});
    nori::audio::update();
    EXPECT_FALSE(nori::audio::is_finished(fade_voice.get()));

    nori::audio::fade_out_and_stop(fade_voice.get(), 0.04f);
    EXPECT_TRUE(wait_until_finished(fade_voice.get(), std::chrono::milliseconds{2000}));

    const nori::audio::unique_voice_handle zero_fade{nori::audio::play(sound.get(), {.looping = true})};
    ASSERT_TRUE(zero_fade);
    nori::audio::fade_out_and_stop(zero_fade.get(), 0.0f);
    EXPECT_TRUE(nori::audio::is_finished(zero_fade.get()));

    const nori::audio::unique_voice_handle paused_fade{nori::audio::play(sound.get(), {.looping = true, .paused = true})};
    ASSERT_TRUE(paused_fade);
    nori::audio::fade_out_and_stop(paused_fade.get(), 0.5f);
    EXPECT_TRUE(nori::audio::is_finished(paused_fade.get()));
}
} // namespace
