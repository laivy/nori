#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/fixed_timestep.hpp>
#include <nori/core/time.hpp>
#include <nori/ecs/schedule.hpp>
#include <nori/ecs/world.hpp>

namespace
{
class configured_system final : public nori::ecs::system
{
public:
    explicit configured_system(std::unique_ptr<int> value) :
        value_{std::move(value)}
    {
    }

    void run(const nori::ecs::system_context& context) override
    {
        *context.owner.find_singleton<int>() += *value_;
    }

private:
    std::unique_ptr<int> value_;
};

class stateful_counter_system final : public nori::ecs::system
{
public:
    stateful_counter_system() :
        calls_{0}
    {
    }

    void run(const nori::ecs::system_context& context) override
    {
        ++calls_;
        *context.owner.find_singleton<int>() = calls_;
    }

private:
    int calls_;
};

struct run_log
{
    std::string calls;
    nori::ecs::world* observed_world;
    nori::ecs::command_buffer* observed_commands;
};

struct activation_request
{
    nori::ecs::schedule* target_schedule;
    bool enabled;
    bool applied;
};

class unregistered_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context&) override
    {
    }
};

class second_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        if (run_log* const log{context.owner.find_singleton<run_log>()})
        {
            log->calls += 'b';
        }
    }
};

class first_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        if (activation_request* const request{context.owner.find_singleton<activation_request>()})
        {
            request->applied = request->target_schedule->set_enabled<second_system>(request->enabled);
        }
        if (run_log* const log{context.owner.find_singleton<run_log>()})
        {
            log->calls += 'a';
            log->observed_world = &context.owner;
            log->observed_commands = &context.commands;
        }
    }
};

template <int Tag>
class dynamic_added_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        if (int* const count{context.owner.find_singleton<int>()})
        {
            ++(*count);
        }
    }
};

class add_systems_during_run_system final : public nori::ecs::system
{
public:
    explicit add_systems_during_run_system(nori::ecs::schedule* owner_schedule) :
        schedule_{owner_schedule},
        added_{false}
    {
    }

    void run(const nori::ecs::system_context&) override
    {
        if (added_)
        {
            return;
        }
        added_ = true;
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<0>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<1>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<2>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<3>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<4>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<5>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<6>>());
        EXPECT_TRUE(schedule_->add_system<dynamic_added_system<7>>());
    }

private:
    nori::ecs::schedule* schedule_;
    bool added_;
};

struct queued_marker
{
    int value;
};

struct command_flush_log
{
    std::size_t producer_seen;
    std::size_t same_run_observer_seen;
    std::size_t next_schedule_seen;
    std::vector<std::size_t> fixed_seen;
};

std::size_t count_markers(const nori::ecs::world& world)
{
    std::size_t count{0};
    world.view<const queued_marker>().each([&](const queued_marker&)
    {
        ++count;
    });
    return count;
}

class pre_queue_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.commands.create().add<queued_marker>(1);
    }
};

class fixed_queue_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<command_flush_log>()->fixed_seen.push_back(count_markers(context.owner));
        context.commands.create().add<queued_marker>(2);
    }
};

class producer_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<command_flush_log>()->producer_seen = count_markers(context.owner);
        context.commands.create().add<queued_marker>(3);
    }
};

class same_run_observer_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<command_flush_log>()->same_run_observer_seen = count_markers(context.owner);
    }
};

class next_schedule_observer_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<command_flush_log>()->next_schedule_seen = count_markers(context.owner);
    }
};

struct pipeline_log
{
    std::string calls;
    std::vector<std::uint64_t> ticks;
    std::vector<float> fixed_deltas;
    std::vector<double> fixed_elapsed;
    nori::core::frame_time last_frame;
    float last_alpha;
};

class pre_phase_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<pipeline_log>()->calls += 'p';
    }
};

class fixed_phase_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        const nori::core::fixed_time* const time{context.owner.find_singleton<nori::core::fixed_time>()};
        pipeline_log* const log{context.owner.find_singleton<pipeline_log>()};
        log->calls += 's';
        log->ticks.push_back(time->tick);
        log->fixed_deltas.push_back(time->delta_seconds);
        log->fixed_elapsed.push_back(time->elapsed_seconds);
    }
};

class update_phase_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        pipeline_log* const log{context.owner.find_singleton<pipeline_log>()};
        log->calls += 'u';
        log->last_frame = *context.owner.find_singleton<nori::core::frame_time>();
        log->last_alpha = context.owner.find_singleton<nori::core::fixed_timestep>()->alpha();
    }
};

class post_phase_system final : public nori::ecs::system
{
public:
    void run(const nori::ecs::system_context& context) override
    {
        context.owner.find_singleton<pipeline_log>()->calls += 'q';
    }
};

template <typename System>
concept can_add_system = requires(nori::ecs::schedule& s) {
    s.add_system<System>();
};

template <typename System>
concept can_set_enabled = requires(nori::ecs::schedule& s) {
    s.set_enabled<System>(false);
};

static_assert(can_add_system<first_system>);
static_assert(can_set_enabled<first_system>);
static_assert(!can_add_system<const first_system>);
static_assert(!can_set_enabled<const first_system>);

TEST(schedule_test, forwards_move_only_constructor_arguments)
{
    nori::ecs::world world;
    int* const result{world.add_singleton<int>(0)};
    ASSERT_NE(result, nullptr);

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<configured_system>(std::make_unique<int>(3)));
    schedule.run(world);
    EXPECT_EQ(*result, 3);
}

TEST(schedule_test, rejects_duplicate_system_types_without_consuming_arguments)
{
    nori::ecs::world world;
    int* const result{world.add_singleton<int>(0)};
    ASSERT_NE(result, nullptr);

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<configured_system>(std::make_unique<int>(3)));
    std::unique_ptr<int> duplicate_arg{std::make_unique<int>(7)};

    EXPECT_FALSE(schedule.add_system<configured_system>(std::move(duplicate_arg)));
    ASSERT_NE(duplicate_arg, nullptr);
    EXPECT_EQ(*duplicate_arg, 7);

    schedule.run(world);
    EXPECT_EQ(*result, 3);
}

TEST(schedule_test, allows_same_system_type_with_independent_state_per_schedule)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    int* const first_result{first_world.add_singleton<int>(0)};
    int* const second_result{second_world.add_singleton<int>(0)};
    ASSERT_NE(first_result, nullptr);
    ASSERT_NE(second_result, nullptr);

    nori::ecs::schedule first_schedule;
    nori::ecs::schedule second_schedule;
    ASSERT_TRUE(first_schedule.add_system<stateful_counter_system>());
    ASSERT_TRUE(second_schedule.add_system<stateful_counter_system>());

    first_schedule.run(first_world);
    second_schedule.run(second_world);
    first_schedule.run(first_world);

    EXPECT_EQ(*first_result, 2);
    EXPECT_EQ(*second_result, 1);
}

TEST(schedule_test, runs_enabled_systems_in_registration_order_and_passes_context)
{
    nori::ecs::world world;
    run_log* const log{world.add_singleton<run_log>()};
    ASSERT_NE(log, nullptr);

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<first_system>());
    ASSERT_TRUE(schedule.add_system<second_system>());

    schedule.run(world);

    EXPECT_EQ(log->calls, "ab");
    EXPECT_EQ(log->observed_world, &world);
    EXPECT_NE(log->observed_commands, nullptr);
}

TEST(schedule_test, checks_system_registration_with_has_system)
{
    nori::ecs::world world;
    nori::ecs::schedule schedule;
    const nori::ecs::schedule& view{schedule};
    EXPECT_FALSE(view.has_system<unregistered_system>());

    ASSERT_TRUE(schedule.add_system<unregistered_system>());
    EXPECT_TRUE(view.has_system<unregistered_system>());
    EXPECT_TRUE(schedule.has_system<unregistered_system>());

    ASSERT_TRUE(schedule.set_enabled<unregistered_system>(false));
    EXPECT_TRUE(view.has_system<unregistered_system>());

    world.clear();
    EXPECT_TRUE(view.has_system<unregistered_system>());
}

TEST(schedule_test, rejects_unregistered_and_isolates_disabling_per_schedule)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    run_log* const first_log{first_world.add_singleton<run_log>()};
    run_log* const second_log{second_world.add_singleton<run_log>()};
    ASSERT_NE(first_log, nullptr);
    ASSERT_NE(second_log, nullptr);

    nori::ecs::schedule first_schedule;
    nori::ecs::schedule second_schedule;
    ASSERT_TRUE(first_schedule.add_system<second_system>());
    ASSERT_TRUE(second_schedule.add_system<second_system>());

    EXPECT_FALSE(first_schedule.set_enabled<unregistered_system>(false));
    ASSERT_TRUE(first_schedule.set_enabled<second_system>(false));
    EXPECT_TRUE(first_schedule.set_enabled<second_system>(false));

    first_schedule.run(first_world);
    second_schedule.run(second_world);

    EXPECT_TRUE(first_log->calls.empty());
    EXPECT_EQ(second_log->calls, "b");

    ASSERT_TRUE(first_schedule.set_enabled<second_system>(true));
    first_schedule.run(first_world);

    EXPECT_EQ(first_log->calls, "b");
}

TEST(schedule_test, applies_activation_changes_before_the_next_system_call)
{
    nori::ecs::world world;
    run_log* const log{world.add_singleton<run_log>()};
    ASSERT_NE(log, nullptr);

    nori::ecs::schedule schedule;
    activation_request* const request{world.add_singleton<activation_request>(&schedule, false, false)};
    ASSERT_NE(request, nullptr);
    ASSERT_TRUE(schedule.add_system<first_system>());
    ASSERT_TRUE(schedule.add_system<second_system>());

    schedule.run(world);

    EXPECT_TRUE(request->applied);
    EXPECT_EQ(log->calls, "a");

    request->enabled = true;
    request->applied = false;
    schedule.run(world);

    EXPECT_TRUE(request->applied);
    EXPECT_EQ(log->calls, "aab");
}

TEST(schedule_test, defers_systems_added_during_run_until_the_next_run)
{
    nori::ecs::world world;
    int* const count{world.add_singleton<int>(0)};
    run_log* const log{world.add_singleton<run_log>()};
    ASSERT_NE(count, nullptr);
    ASSERT_NE(log, nullptr);

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<add_systems_during_run_system>(&schedule));
    ASSERT_TRUE(schedule.add_system<second_system>());

    schedule.run(world);
    EXPECT_EQ(*count, 0);
    EXPECT_EQ(log->calls, "b");

    schedule.run(world);
    EXPECT_EQ(*count, 8);
    EXPECT_EQ(log->calls, "bb");
}

TEST(schedule_test, flushes_commands_at_end_of_run)
{
    nori::ecs::world world;
    command_flush_log* const log{world.add_singleton<command_flush_log>()};
    ASSERT_NE(log, nullptr);

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<producer_system>());
    ASSERT_TRUE(schedule.add_system<same_run_observer_system>());

    nori::ecs::schedule next_schedule;
    ASSERT_TRUE(next_schedule.add_system<next_schedule_observer_system>());

    schedule.run(world);
    EXPECT_EQ(log->producer_seen, 0u);
    EXPECT_EQ(log->same_run_observer_seen, 0u);

    next_schedule.run(world);
    EXPECT_EQ(log->next_schedule_seen, 1u);

    schedule.run(world);
    EXPECT_EQ(log->producer_seen, 1u);
    EXPECT_EQ(log->same_run_observer_seen, 1u);
}

TEST(schedule_test, preserves_systems_and_enabled_state_across_move_operations)
{
    nori::ecs::world world;
    run_log* const log{world.add_singleton<run_log>()};
    ASSERT_NE(log, nullptr);

    nori::ecs::schedule original;
    ASSERT_TRUE(original.add_system<first_system>());
    ASSERT_TRUE(original.add_system<second_system>());
    ASSERT_TRUE(original.set_enabled<second_system>(false));

    nori::ecs::schedule move_constructed{std::move(original)};
    EXPECT_TRUE(move_constructed.has_system<first_system>());
    EXPECT_TRUE(move_constructed.has_system<second_system>());
    move_constructed.run(world);
    EXPECT_EQ(log->calls, "a");

    nori::ecs::schedule move_assigned;
    move_assigned = std::move(move_constructed);
    ASSERT_TRUE(move_assigned.set_enabled<second_system>(true));
    move_assigned.run(world);
    EXPECT_EQ(log->calls, "aab");
}

TEST(schedule_test, composes_multiple_schedules_with_fixed_timestep)
{
    nori::ecs::world world;
    nori::core::fixed_time* const sim_time{world.add_singleton<nori::core::fixed_time>()};
    nori::core::frame_time* const frame{world.add_singleton<nori::core::frame_time>()};
    const nori::core::fixed_timestep::configuration config{8, 4, nori::core::fixed_timestep::backlog_policy::preserve};
    nori::core::fixed_timestep* const timestep{world.add_singleton<nori::core::fixed_timestep>(config)};
    pipeline_log* const log{world.add_singleton<pipeline_log>()};
    command_flush_log* const flush_log{world.add_singleton<command_flush_log>()};
    ASSERT_NE(sim_time, nullptr);
    ASSERT_NE(frame, nullptr);
    ASSERT_NE(timestep, nullptr);
    ASSERT_NE(log, nullptr);
    ASSERT_NE(flush_log, nullptr);

    nori::ecs::schedule pre_schedule;
    nori::ecs::schedule fixed_schedule;
    nori::ecs::schedule update_schedule;
    nori::ecs::schedule post_schedule;

    ASSERT_TRUE(pre_schedule.add_system<pre_phase_system>());
    ASSERT_TRUE(pre_schedule.add_system<pre_queue_system>());
    ASSERT_TRUE(fixed_schedule.add_system<fixed_phase_system>());
    ASSERT_TRUE(fixed_schedule.add_system<fixed_queue_system>());
    ASSERT_TRUE(update_schedule.add_system<update_phase_system>());
    ASSERT_TRUE(update_schedule.add_system<producer_system>());
    ASSERT_TRUE(update_schedule.add_system<same_run_observer_system>());
    ASSERT_TRUE(post_schedule.add_system<next_schedule_observer_system>());
    ASSERT_TRUE(post_schedule.add_system<post_phase_system>());

    const auto run_frame = [&](float unscaled_delta_seconds, float time_scale)
    {
        frame->delta_seconds = unscaled_delta_seconds * time_scale;
        frame->unscaled_delta_seconds = unscaled_delta_seconds;
        frame->elapsed_seconds += frame->delta_seconds;
        frame->unscaled_elapsed_seconds += unscaled_delta_seconds;
        pre_schedule.run(world);

        timestep->advance(frame->delta_seconds);
        while (timestep->step())
        {
            *sim_time = timestep->time();
            fixed_schedule.run(world);
        }

        update_schedule.run(world);
        post_schedule.run(world);
    };

    run_frame(0.125f, 0.5f);
    EXPECT_EQ(log->calls, "puq");
    EXPECT_FLOAT_EQ(log->last_frame.delta_seconds, 0.0625f);
    EXPECT_FLOAT_EQ(log->last_frame.unscaled_delta_seconds, 0.125f);
    EXPECT_FLOAT_EQ(log->last_alpha, 0.5f);
    EXPECT_TRUE(flush_log->fixed_seen.empty());
    EXPECT_EQ(flush_log->producer_seen, 1u);
    EXPECT_EQ(flush_log->same_run_observer_seen, 1u);
    EXPECT_EQ(flush_log->next_schedule_seen, 2u);

    run_frame(0.1875f, 1.0f);
    EXPECT_EQ(log->calls, "puqpssuq");
    EXPECT_EQ(log->ticks, (std::vector<std::uint64_t>{1u, 2u}));
    EXPECT_EQ(log->fixed_deltas, (std::vector<float>{0.125f, 0.125f}));
    EXPECT_EQ(log->fixed_elapsed, (std::vector<double>{0.125, 0.25}));
    EXPECT_DOUBLE_EQ(log->last_frame.elapsed_seconds, 0.25);
    EXPECT_DOUBLE_EQ(log->last_frame.unscaled_elapsed_seconds, 0.3125);
    EXPECT_FLOAT_EQ(log->last_alpha, 0.0f);
    EXPECT_EQ(flush_log->fixed_seen, (std::vector<std::size_t>{3u, 4u}));
}
} // namespace
