#include <limits>
#include <vector>

#include "audio_test_helpers.hpp"

namespace
{
class bus_test : public audio_test_base
{
};

TEST_F(bus_test, controls_master_volume_and_mute)
{
    EXPECT_FLOAT_EQ(nori::audio::master_volume(), 1.0f);
    EXPECT_FALSE(nori::audio::is_master_muted());

    nori::audio::set_master_volume(0.5f);
    EXPECT_FLOAT_EQ(nori::audio::master_volume(), 0.5f);

    nori::audio::set_master_muted(true);
    EXPECT_TRUE(nori::audio::is_master_muted());
    EXPECT_FLOAT_EQ(nori::audio::master_volume(), 0.5f);

    nori::audio::set_master_muted(false);
    EXPECT_FALSE(nori::audio::is_master_muted());
}

TEST_F(bus_test, creates_nested_buses_and_controls_state)
{
    const nori::audio::unique_bus_handle sfx{nori::audio::create_bus({.volume = 0.8f})};
    ASSERT_TRUE(sfx);
    EXPECT_FLOAT_EQ(nori::audio::volume(sfx.get()), 0.8f);
    EXPECT_FALSE(nori::audio::is_muted(sfx.get()));
    EXPECT_FALSE(nori::audio::is_paused(sfx.get()));

    const nori::audio::unique_bus_handle weapon{nori::audio::create_bus({.parent = sfx.get(), .muted = true})};
    ASSERT_TRUE(weapon);
    EXPECT_FLOAT_EQ(nori::audio::volume(weapon.get()), 1.0f);
    EXPECT_TRUE(nori::audio::is_muted(weapon.get()));

    nori::audio::set_volume(weapon.get(), 0.25f);
    EXPECT_FLOAT_EQ(nori::audio::volume(weapon.get()), 0.25f);
    nori::audio::set_muted(weapon.get(), false);
    EXPECT_FALSE(nori::audio::is_muted(weapon.get()));

    nori::audio::pause(sfx.get());
    EXPECT_TRUE(nori::audio::is_paused(sfx.get()));
    EXPECT_FALSE(nori::audio::is_paused(weapon.get()));
    nori::audio::resume(sfx.get());
    EXPECT_FALSE(nori::audio::is_paused(sfx.get()));
}

TEST_F(bus_test, enforces_max_bus_depth_and_validates_arguments)
{
    EXPECT_FALSE(nori::audio::create_bus({.volume = -0.1f}));

    EXPECT_FALSE(nori::audio::create_bus({.volume = std::numeric_limits<float>::quiet_NaN()}));

    nori::audio::bus_handle stale_parent{};
    {
        const nori::audio::unique_bus_handle temp{nori::audio::create_bus()};
        ASSERT_TRUE(temp);
        stale_parent = temp.get();
    }
    EXPECT_FALSE(nori::audio::create_bus({.parent = stale_parent}));

    std::vector<nori::audio::unique_bus_handle> chain;
    chain.reserve(nori::audio::max_bus_depth);
    nori::audio::bus_handle parent{};
    for (std::uint32_t i{0}; i < nori::audio::max_bus_depth; ++i)
    {
        nori::audio::unique_bus_handle bus{nori::audio::create_bus({.parent = parent})};
        ASSERT_TRUE(bus) << "depth " << (i + 1);
        parent = bus.get();
        chain.push_back(std::move(bus));
    }

    EXPECT_FALSE(nori::audio::create_bus({.parent = parent}));
}

TEST_F(bus_test, pausing_parent_bus_preserves_child_voice_paused_state)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_bus_handle parent{nori::audio::create_bus()};
    ASSERT_TRUE(parent);
    const nori::audio::unique_bus_handle child{nori::audio::create_bus({.parent = parent.get()})};
    ASSERT_TRUE(child);

    const nori::audio::unique_voice_handle active_voice{nori::audio::play(sound.get(), {.bus = child.get(), .looping = true})};
    ASSERT_TRUE(active_voice);
    const nori::audio::unique_voice_handle paused_voice{nori::audio::play(sound.get(), {.bus = child.get(), .looping = true, .paused = true})};
    ASSERT_TRUE(paused_voice);

    EXPECT_TRUE(nori::audio::is_playing(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_playing(paused_voice.get()));
    EXPECT_TRUE(nori::audio::is_paused(paused_voice.get()));

    nori::audio::pause(parent.get());
    EXPECT_FALSE(nori::audio::is_playing(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_playing(paused_voice.get()));
    EXPECT_TRUE(nori::audio::is_paused(paused_voice.get()));

    nori::audio::resume(parent.get());
    EXPECT_TRUE(nori::audio::is_playing(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_paused(active_voice.get()));
    EXPECT_FALSE(nori::audio::is_playing(paused_voice.get()));
    EXPECT_TRUE(nori::audio::is_paused(paused_voice.get()));
}

TEST_F(bus_test, destroying_intermediate_bus_reparents_children_and_stops_direct_voices)
{
    const nori::audio::unique_sound_handle sound{create_silent_sound(nori::resource::audio_format::pcm_s16, 48000, 1, 48000)};
    ASSERT_TRUE(sound);

    const nori::audio::unique_bus_handle root{nori::audio::create_bus()};
    ASSERT_TRUE(root);
    nori::audio::unique_bus_handle middle{nori::audio::create_bus({.parent = root.get()})};
    ASSERT_TRUE(middle);
    const nori::audio::unique_bus_handle leaf{nori::audio::create_bus({.parent = middle.get()})};
    ASSERT_TRUE(leaf);

    const nori::audio::unique_voice_handle middle_voice{nori::audio::play(sound.get(), {.bus = middle.get(), .looping = true})};
    ASSERT_TRUE(middle_voice);
    const nori::audio::unique_voice_handle leaf_voice{nori::audio::play(sound.get(), {.bus = leaf.get(), .looping = true})};
    ASSERT_TRUE(leaf_voice);
    ASSERT_TRUE(nori::audio::play_one_shot(sound.get(), {.bus = middle.get()}));

    nori::audio::pause(middle.get());
    EXPECT_FALSE(nori::audio::is_playing(leaf_voice.get()));

    middle.reset();

    EXPECT_TRUE(nori::audio::is_finished(middle_voice.get()));
    EXPECT_TRUE(nori::audio::is_playing(leaf_voice.get()));

    nori::audio::pause(root.get());
    EXPECT_FALSE(nori::audio::is_playing(leaf_voice.get()));
    nori::audio::resume(root.get());
    EXPECT_TRUE(nori::audio::is_playing(leaf_voice.get()));
}

TEST_F(bus_test, destroying_intermediate_bus_reduces_descendant_depth)
{
    std::vector<nori::audio::unique_bus_handle> chain;
    chain.reserve(nori::audio::max_bus_depth);
    nori::audio::bus_handle parent{};
    for (std::uint32_t i{0}; i < nori::audio::max_bus_depth; ++i)
    {
        nori::audio::unique_bus_handle bus{nori::audio::create_bus({.parent = parent})};
        ASSERT_TRUE(bus) << "depth " << (i + 1);
        parent = bus.get();
        chain.push_back(std::move(bus));
    }

    EXPECT_FALSE(nori::audio::create_bus({.parent = chain.back().get()}));

    chain[1].reset();

    const nori::audio::unique_bus_handle extended{nori::audio::create_bus({.parent = chain.back().get()})};
    ASSERT_TRUE(extended);

    EXPECT_FALSE(nori::audio::create_bus({.parent = extended.get()}));
}
} // namespace
