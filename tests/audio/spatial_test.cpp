#include <chrono>
#include <limits>
#include <numbers>
#include <thread>
#include <vector>

#include "audio_test_helpers.hpp"

namespace
{
class spatial_test : public audio_test_base
{
};

constexpr float pi{std::numbers::pi_v<float>};
constexpr float two_pi{2.0f * pi};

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

TEST_F(spatial_test, configures_listener_properties)
{
    nori::audio::set_listener({});
    nori::audio::set_listener({.position = {1.0f, 2.0f, 3.0f}, .forward = nori::math::vec3{0.0f, 0.0f, 2.0f}, .up = nori::math::vec3{0.0f, 3.0f, 0.0f}, .velocity = {-1.0f, 0.5f, 4.0f}, .cone = nori::audio::cone_desc{pi * 0.5f, pi, 0.25f}});

    nori::audio::set_listener_position({-4.0f, 1.5f, 7.0f});
    nori::audio::set_listener_orientation({1.0f, 0.0f, 1.0f});
    nori::audio::set_listener_orientation({0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f});
    nori::audio::set_listener_velocity({0.0f, 0.0f, 5.0f});
    nori::audio::set_listener_cone({0.0f, two_pi, 0.5f});

    const auto sound{create_silent_sound(nori::resource::audio_format::pcm_f32, 48000, 1, 2400)};
    ASSERT_TRUE(sound);

    const auto voice{nori::audio::play(sound->get(), {.spatial = nori::audio::spatial_desc{.position = {2.0f, 0.0f, 5.0f}}})};
    ASSERT_TRUE(voice) << nori::audio::to_string(voice.error());
    EXPECT_TRUE(nori::audio::is_playing(voice->get()));
    EXPECT_TRUE(nori::audio::is_spatialized(voice->get()));
}

TEST_F(spatial_test, plays_spatialized_one_shot_and_voice)
{
    const auto sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 4800)};
    ASSERT_TRUE(sound);

    const auto voice_2d{nori::audio::play(sound->get(), {.pan = -0.25f})};
    ASSERT_TRUE(voice_2d) << nori::audio::to_string(voice_2d.error());
    EXPECT_FALSE(nori::audio::is_spatialized(voice_2d->get()));

    const auto root_bus{nori::audio::create_bus({})};
    ASSERT_TRUE(root_bus);
    const auto child_bus{nori::audio::create_bus({.parent = root_bus->get(), .volume = 0.8f})};
    ASSERT_TRUE(child_bus);

    const nori::audio::spatial_desc spatial{
        .position = {3.0f, 1.0f, -2.0f},
        .direction = nori::math::vec3{0.0f, 0.0f, -1.0f},
        .velocity = {0.5f, 0.0f, 1.0f},
        .positioning = nori::audio::positioning_mode::absolute,
        .attenuation = nori::audio::attenuation_model::linear,
        .min_distance = 1.0f,
        .max_distance = 25.0f,
        .rolloff = 1.5f,
        .min_gain = 0.05f,
        .max_gain = 0.9f,
        .cone = nori::audio::cone_desc{pi * 0.25f, pi * 0.75f, 0.2f},
        .doppler_factor = 1.0f
    };

    ASSERT_TRUE(nori::audio::play_one_shot(sound->get(), {.spatial = spatial}));
    ASSERT_TRUE(nori::audio::play_one_shot(sound->get(), {.bus = child_bus->get(), .volume = 0.7f, .spatial = spatial}));

    const auto voice_3d{nori::audio::play(sound->get(), {.bus = child_bus->get(), .spatial = spatial})};
    ASSERT_TRUE(voice_3d) << nori::audio::to_string(voice_3d.error());
    EXPECT_TRUE(nori::audio::is_spatialized(voice_3d->get()));

    nori::audio::stop(voice_3d->get());
    EXPECT_TRUE(nori::audio::is_finished(voice_3d->get()));
    EXPECT_TRUE(nori::audio::is_spatialized(voice_3d->get()));

    nori::audio::stop(voice_2d->get());
    EXPECT_FALSE(nori::audio::is_spatialized(voice_2d->get()));

    nori::audio::update();
}

TEST_F(spatial_test, updates_spatial_voice_parameters_live)
{
    const auto sound{create_silent_sound(nori::resource::audio_format::pcm_f32, 48000, 1, 24000)};
    ASSERT_TRUE(sound);

    const auto voice_3d{nori::audio::play(sound->get(), {.looping = true, .spatial = nori::audio::spatial_desc{}})};
    ASSERT_TRUE(voice_3d) << nori::audio::to_string(voice_3d.error());
    EXPECT_TRUE(nori::audio::is_spatialized(voice_3d->get()));

    nori::audio::set_position(voice_3d->get(), {5.0f, 0.0f, 10.0f});
    nori::audio::set_velocity(voice_3d->get(), {1.0f, 2.0f, -3.0f});
    nori::audio::set_direction(voice_3d->get(), {0.0f, 0.0f, 3.0f});

    nori::audio::set_attenuation_model(voice_3d->get(), nori::audio::attenuation_model::inverse);
    nori::audio::set_attenuation_model(voice_3d->get(), nori::audio::attenuation_model::linear);
    nori::audio::set_attenuation_model(voice_3d->get(), nori::audio::attenuation_model::exponential);
    nori::audio::set_attenuation_model(voice_3d->get(), nori::audio::attenuation_model::none);

    nori::audio::set_positioning(voice_3d->get(), nori::audio::positioning_mode::relative);
    nori::audio::set_positioning(voice_3d->get(), nori::audio::positioning_mode::absolute);

    nori::audio::set_distance_range(voice_3d->get(), 2.0f, 40.0f);
    nori::audio::set_rolloff(voice_3d->get(), 2.0f);
    nori::audio::set_gain_range(voice_3d->get(), 0.1f, 0.8f);
    nori::audio::set_cone(voice_3d->get(), {pi * 0.5f, pi, 0.3f});
    nori::audio::set_doppler_factor(voice_3d->get(), 1.2f);
    nori::audio::set_doppler_factor(voice_3d->get(), 0.0f);

    nori::audio::set_pan(voice_3d->get(), 0.5f);
    EXPECT_TRUE(nori::audio::is_playing(voice_3d->get()));

    const auto voice_2d{nori::audio::play(sound->get(), {.looping = true})};
    ASSERT_TRUE(voice_2d) << nori::audio::to_string(voice_2d.error());
    EXPECT_FALSE(nori::audio::is_spatialized(voice_2d->get()));
    nori::audio::set_position(voice_2d->get(), {1.0f, 2.0f, 3.0f});
    nori::audio::set_velocity(voice_2d->get(), {1.0f, 0.0f, 0.0f});
    nori::audio::set_direction(voice_2d->get(), {0.0f, 1.0f, 0.0f});
    nori::audio::set_attenuation_model(voice_2d->get(), nori::audio::attenuation_model::linear);
    nori::audio::set_positioning(voice_2d->get(), nori::audio::positioning_mode::relative);
    nori::audio::set_distance_range(voice_2d->get(), 1.0f, 10.0f);
    nori::audio::set_rolloff(voice_2d->get(), 1.0f);
    nori::audio::set_gain_range(voice_2d->get(), 0.0f, 1.0f);
    nori::audio::set_cone(voice_2d->get(), {pi, pi, 0.5f});
    nori::audio::set_doppler_factor(voice_2d->get(), 0.5f);
    EXPECT_TRUE(nori::audio::is_playing(voice_2d->get()));

    nori::audio::stop(voice_3d->get());
    nori::audio::set_position(voice_3d->get(), {2.0f, 0.0f, 0.0f});
    nori::audio::set_velocity(voice_3d->get(), {0.0f, 1.0f, 0.0f});
    nori::audio::set_direction(voice_3d->get(), {1.0f, 0.0f, 0.0f});
    nori::audio::set_attenuation_model(voice_3d->get(), nori::audio::attenuation_model::none);
    nori::audio::set_positioning(voice_3d->get(), nori::audio::positioning_mode::relative);
    nori::audio::set_distance_range(voice_3d->get(), 1.0f, 5.0f);
    nori::audio::set_rolloff(voice_3d->get(), 0.5f);
    nori::audio::set_gain_range(voice_3d->get(), 0.0f, 1.0f);
    nori::audio::set_cone(voice_3d->get(), {pi, two_pi, 0.0f});
    nori::audio::set_doppler_factor(voice_3d->get(), 1.0f);
    EXPECT_TRUE(nori::audio::is_finished(voice_3d->get()));
}

TEST_F(spatial_test, rejects_invalid_spatial_playback_arguments)
{
    const auto sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 2400)};
    ASSERT_TRUE(sound);

    const float nan{std::numeric_limits<float>::quiet_NaN()};
    const float inf{std::numeric_limits<float>::infinity()};

    const auto expect_rejected = [&](nori::audio::voice_desc desc)
    {
        const auto voice_res{nori::audio::play(sound->get(), desc)};
        ASSERT_FALSE(voice_res);
        EXPECT_EQ(voice_res.error(), nori::audio::error_code::invalid_argument);

        const auto one_shot_res{nori::audio::play_one_shot(sound->get(), {.bus = desc.bus, .volume = desc.volume, .pitch = desc.pitch, .pan = desc.pan, .spatial = desc.spatial})};
        ASSERT_FALSE(one_shot_res);
        EXPECT_EQ(one_shot_res.error(), nori::audio::error_code::invalid_argument);
    };

    expect_rejected({.pan = 0.25f, .spatial = nori::audio::spatial_desc{}});
    expect_rejected({.pan = -0.1f, .spatial = nori::audio::spatial_desc{}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.position = {nan, 0.0f, 0.0f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.position = {0.0f, inf, 0.0f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.velocity = {0.0f, 0.0f, nan}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.velocity = {-inf, 0.0f, 0.0f}}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.direction = nori::math::vec3{0.0f, 0.0f, 0.0f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.direction = nori::math::vec3{nan, 0.0f, 1.0f}}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.attenuation = nori::audio::attenuation_model{99}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.positioning = nori::audio::positioning_mode{99}}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.min_distance = 0.0f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_distance = -1.0f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_distance = nan}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_distance = 5.0f, .max_distance = 2.0f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.max_distance = 0.5f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.max_distance = inf}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.rolloff = -0.5f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.rolloff = nan}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.min_gain = -0.1f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_gain = nan}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_gain = 1.5f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.min_gain = 0.8f, .max_gain = 0.4f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.max_gain = inf}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{-0.1f, 1.0f, 0.5f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{2.0f, 1.0f, 0.5f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{0.5f, two_pi + 0.1f, 0.5f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{0.5f, 1.0f, -0.1f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{0.5f, 1.0f, 1.1f}}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.cone = nori::audio::cone_desc{nan, 1.0f, 0.5f}}});

    expect_rejected({.spatial = nori::audio::spatial_desc{.doppler_factor = -0.1f}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.doppler_factor = nan}});
    expect_rejected({.spatial = nori::audio::spatial_desc{.doppler_factor = inf}});
}

TEST_F(spatial_test, supports_3d_streaming_and_fade_out)
{
    const std::vector<std::byte> flac_bytes{nori_test::make_silent_flac(1, 48000, 4096)};
    const auto stream_sound{nori::audio::create_sound(nori::resource::audio_view{.format = nori::resource::audio_format::flac, .sample_rate = 48000, .channels = 1, .frame_count = 4096, .data = flac_bytes}, nori::audio::sound_load_mode::stream)};
    ASSERT_TRUE(stream_sound) << nori::audio::to_string(stream_sound.error());

    const auto voice{nori::audio::play(stream_sound->get(), {.looping = true, .spatial = nori::audio::spatial_desc{.position = {1.0f, 0.0f, 3.0f}}})};
    ASSERT_TRUE(voice) << nori::audio::to_string(voice.error());
    EXPECT_TRUE(nori::audio::is_spatialized(voice->get()));
    EXPECT_TRUE(nori::audio::is_playing(voice->get()));

    nori::audio::fade_volume(voice->get(), 0.4f, 0.02f);
    std::this_thread::sleep_for(std::chrono::milliseconds{30});
    nori::audio::update();
    EXPECT_TRUE(nori::audio::is_playing(voice->get()));

    nori::audio::fade_out_and_stop(voice->get(), 0.04f);
    EXPECT_TRUE(wait_until_finished(voice->get(), std::chrono::milliseconds{500}));
    EXPECT_TRUE(nori::audio::is_spatialized(voice->get()));
}
} // namespace
