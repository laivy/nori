#include <cstdint>
#include <initializer_list>
#include <limits>
#include <type_traits>

#include <gtest/gtest.h>

#include <nori/core/fixed_timestep.hpp>

namespace
{
using backlog_policy = nori::core::fixed_timestep::backlog_policy;

static_assert(!std::is_default_constructible_v<nori::core::fixed_timestep>);

std::uint32_t run_frame(nori::core::fixed_timestep& timestep, float delta_seconds)
{
    timestep.advance(delta_seconds);
    std::uint32_t steps{0};
    while (timestep.step())
    {
        ++steps;
    }
    return steps;
}

TEST(fixed_timestep_test, carries_unconsumed_steps_into_the_next_frame)
{
    nori::core::fixed_timestep timestep{{8, 2, backlog_policy::preserve}};
    timestep.advance(0.3125f);
    ASSERT_TRUE(timestep.step());
    EXPECT_FLOAT_EQ(timestep.alpha(), 1.0f);
    EXPECT_EQ(run_frame(timestep, 0.0f), 1u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
    EXPECT_EQ(timestep.time().tick, 2u);
}

TEST(fixed_timestep_test, runs_at_sixty_hertz_and_preserves_backlog)
{
    nori::core::fixed_timestep timestep{{60, 4, backlog_policy::preserve}};
    EXPECT_FLOAT_EQ(timestep.time().delta_seconds, 1.0f / 60.0f);
    EXPECT_EQ(timestep.time().tick, 0u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);

    EXPECT_EQ(run_frame(timestep, timestep.time().delta_seconds), 1u);
    EXPECT_EQ(run_frame(timestep, 5.5f / 60.0f), 4u);
    EXPECT_EQ(run_frame(timestep, 0.0f), 1u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
}

TEST(fixed_timestep_test, accumulates_fractional_deltas_across_frames)
{
    nori::core::fixed_timestep timestep{{8, 4, backlog_policy::preserve}};

    EXPECT_EQ(run_frame(timestep, 0.0f), 0u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);

    EXPECT_EQ(run_frame(timestep, 0.0625f), 0u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);

    EXPECT_EQ(run_frame(timestep, 0.3125f), 3u);
    EXPECT_FLOAT_EQ(timestep.time().delta_seconds, 0.125f);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
}

TEST(fixed_timestep_test, carries_time_just_below_a_tick_boundary_across_frames)
{
    nori::core::fixed_timestep timestep{{50, 4, backlog_policy::preserve}};
    EXPECT_EQ(run_frame(timestep, timestep.time().delta_seconds), 0u);
    EXPECT_EQ(run_frame(timestep, 0.01f), 1u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);

    timestep.reset();
    EXPECT_EQ(run_frame(timestep, 0.08f), 3u);
    EXPECT_EQ(run_frame(timestep, 0.01f), 1u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
}

TEST(fixed_timestep_test, preserves_fractional_time_across_non_matching_frame_and_tick_rates)
{
    nori::core::fixed_timestep timestep{{50, 4, backlog_policy::preserve}};
    constexpr float frame_delta{1.0f / 144.0f};
    std::uint32_t steps{0};
    for (int i{0}; i < 144; ++i)
    {
        steps += run_frame(timestep, frame_delta);
    }
    EXPECT_EQ(steps, 50u);
    const double total_ticks{static_cast<double>(frame_delta) * 144 * 50};
    EXPECT_FLOAT_EQ(timestep.alpha(), static_cast<float>(total_ticks - steps));
}

TEST(fixed_timestep_test, handles_whole_second_backlog_at_sixty_hertz)
{
    nori::core::fixed_timestep preserving{{60, 4, backlog_policy::preserve}};
    EXPECT_EQ(run_frame(preserving, 1.0f), 4u);
    for (int i{0}; i < 14; ++i)
    {
        EXPECT_EQ(run_frame(preserving, 0.0f), 4u);
    }
    EXPECT_FLOAT_EQ(preserving.alpha(), 0.0f);

    nori::core::fixed_timestep discarding{{60, 4, backlog_policy::discard}};
    EXPECT_EQ(run_frame(discarding, 1.0f), 4u);
    EXPECT_FLOAT_EQ(discarding.alpha(), 0.0f);
    EXPECT_EQ(run_frame(discarding, 0.001f), 0u);
    EXPECT_FLOAT_EQ(discarding.alpha(), 0.06f);
}

TEST(fixed_timestep_test, preserves_whole_ticks_across_many_capped_frames)
{
    constexpr nori::core::fixed_timestep::configuration config{16390, 4, backlog_policy::preserve};
    nori::core::fixed_timestep timestep{config};
    ASSERT_EQ(run_frame(timestep, 1.0f), config.max_steps);
    for (std::uint32_t i{1}; i < config.hz / config.max_steps; ++i)
    {
        ASSERT_EQ(run_frame(timestep, 0.0f), config.max_steps);
    }
    EXPECT_EQ(run_frame(timestep, 0.0f), config.hz % config.max_steps);
    EXPECT_EQ(timestep.time().tick, config.hz);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
}

TEST(fixed_timestep_test, elapsed_time_counts_only_executed_ticks)
{
    nori::core::fixed_timestep timestep{{60, 4, backlog_policy::discard}};
    EXPECT_FALSE(timestep.step());
    timestep.advance(0.1f);
    EXPECT_DOUBLE_EQ(timestep.time().elapsed_seconds, 0.0);
    for (std::uint32_t i{1}; i <= 4; ++i)
    {
        ASSERT_TRUE(timestep.step());
        const nori::core::fixed_time time{timestep.time()};
        EXPECT_EQ(time.tick, i);
        EXPECT_DOUBLE_EQ(time.elapsed_seconds, i / 60.0);
        EXPECT_FLOAT_EQ(time.delta_seconds, 1.0f / 60.0f);
    }
    EXPECT_FALSE(timestep.step());
    EXPECT_EQ(timestep.time().tick, 4u);
    EXPECT_DOUBLE_EQ(timestep.time().elapsed_seconds, 4.0 / 60.0);
}

TEST(fixed_timestep_test, caps_steps_and_preserves_or_discards_whole_tick_backlog)
{
    nori::core::fixed_timestep preserving{{8, 2, backlog_policy::preserve}};
    nori::core::fixed_timestep discarding{{8, 2, backlog_policy::discard}};

    EXPECT_EQ(run_frame(preserving, 0.6875f), 2u);
    EXPECT_EQ(run_frame(discarding, 0.6875f), 2u);
    EXPECT_FLOAT_EQ(preserving.alpha(), 1.0f);
    EXPECT_FLOAT_EQ(discarding.alpha(), 0.5f);

    EXPECT_EQ(run_frame(preserving, 0.0f), 2u);
    EXPECT_EQ(run_frame(discarding, 0.0f), 0u);

    EXPECT_EQ(run_frame(preserving, 0.0625f), 2u);
    EXPECT_EQ(run_frame(discarding, 0.0625f), 1u);
    EXPECT_FLOAT_EQ(discarding.alpha(), 0.0f);
}

TEST(fixed_timestep_test, reset_clears_pending_steps_remaining_time_and_tick)
{
    nori::core::fixed_timestep timestep{{8, 4, backlog_policy::preserve}};
    timestep.advance(0.3125f);
    ASSERT_TRUE(timestep.step());

    timestep.reset();
    EXPECT_FALSE(timestep.step());
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
    EXPECT_EQ(timestep.time().tick, 0u);
    EXPECT_DOUBLE_EQ(timestep.time().elapsed_seconds, 0.0);

    EXPECT_EQ(run_frame(timestep, 0.0625f), 0u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
}

TEST(fixed_timestep_test, ignores_invalid_deltas_without_corrupting_accumulated_time)
{
    nori::core::fixed_timestep timestep{{8, 4, backlog_policy::preserve}};

    EXPECT_EQ(run_frame(timestep, 0.0625f), 0u);
    EXPECT_EQ(run_frame(timestep, -1.0f), 0u);
    EXPECT_EQ(run_frame(timestep, std::numeric_limits<float>::quiet_NaN()), 0u);
    EXPECT_EQ(run_frame(timestep, std::numeric_limits<float>::infinity()), 0u);
    EXPECT_EQ(run_frame(timestep, -std::numeric_limits<float>::infinity()), 0u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);

    EXPECT_EQ(run_frame(timestep, 0.0625f), 1u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
}

TEST(fixed_timestep_test, ignores_infinite_delta_without_changing_pending_steps)
{
    for (const backlog_policy backlog : {backlog_policy::preserve, backlog_policy::discard})
    {
        nori::core::fixed_timestep timestep{{8, 4, backlog}};
        timestep.advance(0.3125f);
        ASSERT_TRUE(timestep.step());
        EXPECT_EQ(run_frame(timestep, std::numeric_limits<float>::infinity()), 1u);
        EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
        EXPECT_EQ(run_frame(timestep, 0.0625f), 1u);
    }
}

TEST(fixed_timestep_test, converts_large_finite_deltas_to_ticks_in_double_precision)
{
    nori::core::fixed_timestep timestep{{60, 4, backlog_policy::preserve}};
    ASSERT_EQ(run_frame(timestep, std::numeric_limits<float>::max()), 4u);
    EXPECT_FLOAT_EQ(timestep.alpha(), 1.0f);
    EXPECT_EQ(run_frame(timestep, 0.0f), 4u);
}

TEST(fixed_timestep_test, disables_stepping_safely_when_hz_is_zero)
{
    nori::core::fixed_timestep timestep{{0, 4, backlog_policy::preserve}};
    EXPECT_FLOAT_EQ(timestep.time().delta_seconds, 0.0f);
    EXPECT_DOUBLE_EQ(timestep.time().elapsed_seconds, 0.0);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);

    EXPECT_EQ(run_frame(timestep, 0.5f), 0u);
    EXPECT_FLOAT_EQ(timestep.time().delta_seconds, 0.0f);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
}

TEST(fixed_timestep_test, clamps_alpha_between_zero_and_one)
{
    nori::core::fixed_timestep timestep{{8, 1, backlog_policy::preserve}};

    run_frame(timestep, 0.0625f);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.5f);
    run_frame(timestep, 0.0625f);
    EXPECT_FLOAT_EQ(timestep.alpha(), 0.0f);
    run_frame(timestep, 0.3125f);
    EXPECT_FLOAT_EQ(timestep.alpha(), 1.0f);
}

TEST(fixed_timestep_test, keeps_state_independent_per_instance)
{
    nori::core::fixed_timestep first{{8, 4, backlog_policy::preserve}};
    nori::core::fixed_timestep second{{8, 4, backlog_policy::preserve}};

    EXPECT_EQ(run_frame(first, 0.0625f), 0u);
    EXPECT_EQ(run_frame(second, 0.0625f), 0u);

    EXPECT_EQ(run_frame(first, 0.0625f), 1u);
    EXPECT_FLOAT_EQ(second.alpha(), 0.5f);

    second.advance(0.0625f);
    EXPECT_EQ(first.time().tick, 1u);
    EXPECT_EQ(second.time().tick, 0u);
}
} // namespace
