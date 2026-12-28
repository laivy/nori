#include <chrono>
#include <csignal>
#include <string>
#include <thread>

#include <gtest/gtest.h>

#include <nori/application.hpp>
#include <nori/platform/console.hpp>

#ifdef _WIN32
#include <nori/platform/win32.hpp>
#endif

namespace
{
class loop_test : public testing::Test
{
protected:
#ifndef _WIN32
    void SetUp() override
    {
        ASSERT_TRUE(nori::platform::enable_shutdown_events());
    }

    void TearDown() override
    {
        nori::platform::disable_shutdown_events();
    }
#endif

    static void post_quit()
    {
#ifdef _WIN32
        PostQuitMessage(0);
#else
        EXPECT_EQ(std::raise(SIGTERM), 0);
#endif
    }
};

TEST_F(loop_test, dispatches_events_before_updates_and_leaves_quit_policy_to_the_caller)
{
    nori::application::loop runner{{
        .max_delta_seconds = 1.0f / 256,
        .fixed_timestep = {640, 2, nori::core::fixed_timestep::backlog_policy::discard},
    }};
    std::string phases;
    runner.on_events.bind([&phases](std::span<const nori::platform::event> events)
    {
        phases += 'E';
        EXPECT_EQ(events.size(), 1u);
        EXPECT_TRUE(std::holds_alternative<nori::platform::quit_event>(events.front()));
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    });
    runner.on_pre_update.bind([&phases](nori::core::frame_time time)
    {
        phases += 'P';
        EXPECT_FLOAT_EQ(time.delta_seconds, 1.0f / 256);
        EXPECT_GT(time.unscaled_delta_seconds, time.delta_seconds);
    });
    std::uint64_t tick{};
    runner.on_fixed_update.bind([&phases, &tick](nori::core::fixed_time time)
    {
        phases += 'F';
        ++tick;
        EXPECT_EQ(time.tick, tick);
        EXPECT_FLOAT_EQ(time.delta_seconds, 1.0f / 640);
    });
    runner.on_update.bind([&phases](nori::core::frame_time time)
    {
        phases += 'U';
        EXPECT_DOUBLE_EQ(time.elapsed_seconds, 1.0 / 256);
        EXPECT_DOUBLE_EQ(time.unscaled_elapsed_seconds, time.unscaled_delta_seconds);
    });
    runner.on_render.bind([&phases, &runner](float alpha)
    {
        phases += 'R';
        EXPECT_FLOAT_EQ(alpha, 0.5f);
        EXPECT_TRUE(runner.quit());
    });

    post_quit();
    ASSERT_TRUE(runner.run());
    EXPECT_EQ(phases, "EPFFUR");
}

TEST_F(loop_test, stops_during_a_fixed_update_without_running_later_callbacks)
{
    nori::application::loop runner{{.fixed_timestep = {1000, 4, nori::core::fixed_timestep::backlog_policy::preserve}}};
    runner.on_events.bind([](std::span<const nori::platform::event>)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    });
    int steps{};
    runner.on_fixed_update.bind([&steps, &runner](nori::core::fixed_time)
    {
        ++steps;
        EXPECT_TRUE(runner.quit());
    });
    runner.on_update.bind([](nori::core::frame_time)
    {
        ADD_FAILURE();
    });
    runner.on_render.bind([](float)
    {
        ADD_FAILURE();
    });

    post_quit();
    ASSERT_TRUE(runner.run());
    EXPECT_EQ(steps, 1);
}

TEST_F(loop_test, runs_fixed_updates_without_a_window_or_renderer)
{
    nori::application::loop runner{{
        .frame_limit = 100,
        .fixed_timestep = {100, 4, nori::core::fixed_timestep::backlog_policy::preserve},
    }};
    std::uint64_t ticks{};
    runner.on_fixed_update.bind([&ticks, &runner](nori::core::fixed_time time)
    {
        ++ticks;
        EXPECT_EQ(time.tick, ticks);
        if (ticks == 2)
        {
            EXPECT_TRUE(runner.quit());
        }
    });

    ASSERT_TRUE(runner.run());
    EXPECT_EQ(ticks, 2u);
}

TEST_F(loop_test, processes_events_between_frames_without_advancing_the_deadline)
{
    using clock = std::chrono::steady_clock;
    nori::application::loop runner{{}};
    const clock::time_point start{clock::now()};
    int frames{};
    int batches{};
    runner.on_events.bind([&frames, &batches](std::span<const nori::platform::event>)
    {
        EXPECT_EQ(frames, 1);
        ++batches;
    });
    runner.on_update.bind([&frames, &runner, start](nori::core::frame_time)
    {
        if (++frames == 1)
        {
            runner.set_frame_limit(50);
            post_quit();
            EXPECT_TRUE(nori::platform::wake_events());
            return;
        }
        EXPECT_GE(clock::now() - start, std::chrono::milliseconds{20});
        EXPECT_TRUE(runner.quit());
    });
    runner.on_render.bind([&frames](float alpha)
    {
        EXPECT_EQ(frames, 1);
        EXPECT_FLOAT_EQ(alpha, 0.0f);
    });

    ASSERT_TRUE(runner.run());
    EXPECT_EQ(batches, 1);
    EXPECT_EQ(frames, 2);
}

TEST_F(loop_test, resetting_frame_timer_excludes_loading_and_preserves_simulation_progress)
{
    using clock = std::chrono::steady_clock;
    nori::application::loop runner{{
        .frame_limit = 100,
        .max_delta_seconds = 1.0f / 256,
        .fixed_timestep = {256, 1, nori::core::fixed_timestep::backlog_policy::discard},
    }};
    clock::time_point reset_start;
    double elapsed{};
    std::uint64_t ticks{};
    runner.on_fixed_update.bind([&ticks](nori::core::fixed_time time)
    {
        ++ticks;
        EXPECT_EQ(time.tick, ticks);
    });
    runner.on_update.bind([&ticks, &elapsed, &reset_start, &runner](nori::core::frame_time time)
    {
        if (ticks == 1 && elapsed == 0.0)
        {
            elapsed = time.elapsed_seconds;
            std::this_thread::sleep_for(std::chrono::milliseconds{20});
            reset_start = clock::now();
            runner.reset_frame_timer();
        }
        else if (elapsed > 0.0)
        {
            const std::chrono::duration<float> since_reset{clock::now() - reset_start};
            EXPECT_LE(time.unscaled_delta_seconds, since_reset.count());
            EXPECT_DOUBLE_EQ(time.elapsed_seconds, elapsed + time.delta_seconds);
            elapsed = time.elapsed_seconds;
            if (ticks == 2)
            {
                EXPECT_TRUE(runner.quit());
            }
        }
    });

    ASSERT_TRUE(runner.run());
    EXPECT_EQ(ticks, 2u);
}

TEST_F(loop_test, stopping_from_events_skips_the_frame_and_allows_a_new_run)
{
    nori::application::loop runner{{}};
    runner.on_events.bind([&runner](std::span<const nori::platform::event>)
    {
        EXPECT_TRUE(runner.quit());
    });
    int frames{};
    runner.on_update.bind([&frames, &runner](nori::core::frame_time)
    {
        ++frames;
        EXPECT_TRUE(runner.quit());
    });

    post_quit();
    ASSERT_TRUE(runner.run());
    EXPECT_EQ(frames, 0);
    ASSERT_TRUE(runner.run());
    EXPECT_EQ(frames, 1);
}

TEST_F(loop_test, stops_an_event_only_loop_from_another_thread)
{
    nori::application::loop runner{{}};
    std::jthread worker;
    runner.on_events.bind([&worker, &runner](std::span<const nori::platform::event>)
    {
        worker = std::jthread{[&runner]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds{10});
            EXPECT_TRUE(runner.quit());
        }};
    });

    post_quit();
    ASSERT_TRUE(runner.run());
    EXPECT_TRUE(worker.joinable());
}
} // namespace
