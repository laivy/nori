#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <nori/ecs/command_buffer.hpp>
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

    void update(const nori::ecs::system_update_context& context) override
    {
        *context.owner.find_singleton<int>() += *value_;
    }

private:
    std::unique_ptr<int> value_;
};

struct update_log
{
    std::string calls;
    std::string frame_calls;
    std::vector<float> unscaled_deltas;
    float first_delta;
    float pre_delta;
    float frame_delta;
    float post_delta;
    float second_delta;
    float pre_alpha;
    float fixed_alpha;
    float update_alpha;
    float post_alpha;
    nori::ecs::world* first_world;
    nori::ecs::world* frame_world;
    int frame_updates;
};

struct frame_system_activation
{
    bool enabled;
    bool applied;
};

class unregistered_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context&) override
    {
    }
};

struct queued_marker
{
    int value;
};

struct command_group_log
{
    std::size_t pre_count;
    std::size_t update_same_group_count;
    std::size_t post_count;
    std::vector<std::size_t> fixed_tick_counts;
};

class pre_queue_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.commands.create().add<queued_marker>(1);
    }
};

class fixed_queue_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        std::size_t marker_count{};
        context.owner.view<const queued_marker>().each([&](const queued_marker&)
        {
            ++marker_count;
        });
        context.owner.each<command_group_log>([marker_count](nori::ecs::entity, command_group_log& log)
        {
            log.fixed_tick_counts.push_back(marker_count);
        });
        context.commands.create().add<queued_marker>(2);
    }
};

class update_queue_producer_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        std::size_t marker_count{};
        context.owner.view<const queued_marker>().each([&](const queued_marker&)
        {
            ++marker_count;
        });
        context.owner.each<command_group_log>([marker_count](nori::ecs::entity, command_group_log& log)
        {
            log.pre_count = marker_count;
        });
        context.commands.create().add<queued_marker>(3);
    }
};

class update_queue_observer_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        std::size_t marker_count{};
        context.owner.view<const queued_marker>().each([&](const queued_marker&)
        {
            ++marker_count;
        });
        context.owner.each<command_group_log>([marker_count](nori::ecs::entity, command_group_log& log)
        {
            log.update_same_group_count = marker_count;
        });
    }
};

class post_queue_observer_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        std::size_t marker_count{};
        context.owner.view<const queued_marker>().each([&](const queued_marker&)
        {
            ++marker_count;
        });
        context.owner.each<command_group_log>([marker_count](nori::ecs::entity, command_group_log& log)
        {
            log.post_count = marker_count;
        });
    }
};

class change_time_scale_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.set_time_scale(0.5f);
    }
};

class record_pre_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.each<update_log>([&context](nori::ecs::entity, update_log& log)
        {
            log.calls += 'p';
            log.pre_delta = context.delta_seconds;
            log.pre_alpha = context.fixed_alpha;
            log.unscaled_deltas.push_back(context.unscaled_delta_seconds);
        });
    }
};

class record_first_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.each<update_log>([&context](nori::ecs::entity, update_log& log)
        {
            log.calls += 'a';
            log.first_delta = context.delta_seconds;
            log.fixed_alpha = context.fixed_alpha;
            log.first_world = &context.owner;
            log.unscaled_deltas.push_back(context.unscaled_delta_seconds);
        });
    }
};

class record_second_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.each<update_log>([&context](nori::ecs::entity, update_log& log)
        {
            log.calls += 'b';
            log.second_delta = context.delta_seconds;
            log.unscaled_deltas.push_back(context.unscaled_delta_seconds);
        });
    }
};

class record_frame_system final : public nori::ecs::system
{
public:
    record_frame_system() :
        updates_{0}
    {
    }

    void update(const nori::ecs::system_update_context& context) override
    {
        ++updates_;
        context.owner.each<update_log>([this, &context](nori::ecs::entity, update_log& log)
        {
            log.calls += 'f';
            log.frame_delta = context.delta_seconds;
            log.update_alpha = context.fixed_alpha;
            log.frame_world = &context.owner;
            log.frame_updates = updates_;
            log.unscaled_deltas.push_back(context.unscaled_delta_seconds);
        });
    }

private:
    int updates_;
};

class record_frame_second_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.each<update_log>([](nori::ecs::entity, update_log& log)
        {
            log.frame_calls += 'y';
        });
    }
};

class record_frame_first_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        if (frame_system_activation* const activation{context.owner.find_singleton<frame_system_activation>()})
        {
            activation->applied = context.owner.set_system_enabled<record_frame_second_system>(activation->enabled);
        }
        context.owner.each<update_log>([](nori::ecs::entity, update_log& log)
        {
            log.frame_calls += 'x';
        });
    }
};

class record_post_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        context.owner.each<update_log>([&context](nori::ecs::entity, update_log& log)
        {
            log.calls += 'q';
            log.post_delta = context.delta_seconds;
            log.post_alpha = context.fixed_alpha;
            log.unscaled_deltas.push_back(context.unscaled_delta_seconds);
        });
    }
};

void add_frame_and_fixed_systems(nori::ecs::world& world)
{
    ASSERT_TRUE(world.add_system<record_post_system>(nori::ecs::system_update_group::post_update));
    ASSERT_TRUE(world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));
    ASSERT_TRUE(world.add_system<record_second_system>(nori::ecs::system_update_group::fixed_update));
    ASSERT_TRUE(world.add_system<record_frame_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<record_pre_system>(nori::ecs::system_update_group::pre_update));
}

TEST(system_scheduler_test, forwards_move_only_constructor_arguments)
{
    nori::ecs::world world;
    world.update(1.0f);
    int* const result{world.add_singleton<int>()};
    ASSERT_NE(result, nullptr);

    ASSERT_TRUE(world.add_system<configured_system>(nori::ecs::system_update_group::update, std::make_unique<int>(3)));
    world.update(0.0f);
    EXPECT_EQ(*result, 3);
}

TEST(system_scheduler_test, rejects_duplicate_system_types_across_groups_without_consuming_arguments)
{
    nori::ecs::world world;
    int* const result{world.add_singleton<int>()};
    ASSERT_NE(result, nullptr);
    ASSERT_TRUE(world.add_system<configured_system>(nori::ecs::system_update_group::update, std::make_unique<int>(3)));
    std::unique_ptr<int> duplicate_arg{std::make_unique<int>(7)};

    EXPECT_FALSE(world.add_system<configured_system>(nori::ecs::system_update_group::post_update, std::move(duplicate_arg)));
    ASSERT_NE(duplicate_arg, nullptr);
    EXPECT_EQ(*duplicate_arg, 7);
    world.update(0.0f);
    EXPECT_EQ(*result, 3);
}

TEST(system_scheduler_test, default_fixed_updates_run_at_sixty_hertz)
{
    nori::ecs::world world;
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    ASSERT_TRUE(world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));

    constexpr float fixed_delta{1.0f / 60.0f};
    world.update(fixed_delta);
    EXPECT_EQ(log->calls, "a");
    EXPECT_FLOAT_EQ(log->first_delta, fixed_delta);
}

TEST(system_scheduler_test, default_schedule_preserves_ticks_beyond_the_four_tick_cap)
{
    nori::ecs::world world;
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    ASSERT_TRUE(world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));

    constexpr float fixed_delta{1.0f / 60.0f};
    world.update(5.5f * fixed_delta);
    EXPECT_EQ(log->calls, "aaaa");

    world.update(0.0f);
    EXPECT_EQ(log->calls, "aaaaa");
}

TEST(system_scheduler_test, accumulates_frame_delta_and_runs_fixed_ticks_between_frame_groups)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    add_frame_and_fixed_systems(world);

    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);

    world.update(0.0f);
    EXPECT_EQ(log->calls, "pfq");
    EXPECT_FLOAT_EQ(log->frame_delta, 0.0f);

    world.update(0.0625f);
    EXPECT_EQ(log->calls, "pfqpfq");

    constexpr float delta_seconds{0.3125f};
    world.update(delta_seconds);
    EXPECT_EQ(log->calls, "pfqpfqpabababfq");
    EXPECT_FLOAT_EQ(log->pre_delta, delta_seconds);
    EXPECT_FLOAT_EQ(log->first_delta, 0.125f);
    EXPECT_FLOAT_EQ(log->second_delta, 0.125f);
    EXPECT_FLOAT_EQ(log->frame_delta, delta_seconds);
    EXPECT_FLOAT_EQ(log->post_delta, delta_seconds);
    EXPECT_EQ(log->first_world, &world);
    EXPECT_EQ(log->frame_world, &world);
}

TEST(system_scheduler_test, accumulates_fixed_tick_time_independently_per_world)
{
    nori::ecs::world first_world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    nori::ecs::world second_world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const first_log{first_world.add<update_log>(first_world.create())};
    update_log* const second_log{second_world.add<update_log>(second_world.create())};
    ASSERT_NE(first_log, nullptr);
    ASSERT_NE(second_log, nullptr);
    ASSERT_TRUE(first_world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));
    ASSERT_TRUE(second_world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));

    constexpr float half_tick{0.0625f};
    first_world.update(half_tick);
    second_world.update(half_tick);
    EXPECT_TRUE(first_log->calls.empty());
    EXPECT_TRUE(second_log->calls.empty());

    first_world.update(half_tick);
    EXPECT_EQ(first_log->calls, "a");
    EXPECT_TRUE(second_log->calls.empty());

    second_world.update(half_tick);
    EXPECT_EQ(first_log->calls, "a");
    EXPECT_EQ(second_log->calls, "a");
}

TEST(system_scheduler_test, frame_updates_report_wall_time_and_scaled_delta)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    world.set_time_scale(0.5f);
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    ASSERT_TRUE(world.add_system<record_pre_system>(nori::ecs::system_update_group::pre_update));
    ASSERT_TRUE(world.add_system<record_frame_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<record_post_system>(nori::ecs::system_update_group::post_update));

    constexpr float frame_delta_seconds{0.125f};
    world.update(frame_delta_seconds);
    EXPECT_FLOAT_EQ(log->pre_delta, 0.0625f);
    EXPECT_FLOAT_EQ(log->frame_delta, 0.0625f);
    EXPECT_FLOAT_EQ(log->post_delta, 0.0625f);
    EXPECT_EQ(log->unscaled_deltas, std::vector<float>(3, frame_delta_seconds));

    log->unscaled_deltas.clear();
    world.set_time_scale(2.0f);
    world.update(frame_delta_seconds);
    EXPECT_FLOAT_EQ(log->pre_delta, 0.25f);
    EXPECT_FLOAT_EQ(log->frame_delta, 0.25f);
    EXPECT_FLOAT_EQ(log->post_delta, 0.25f);
    EXPECT_EQ(log->unscaled_deltas, std::vector<float>(3, frame_delta_seconds));
}

TEST(system_scheduler_test, fixed_ticks_use_the_interval_and_its_wall_time_equivalent)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    ASSERT_TRUE(world.add_system<record_first_system>(nori::ecs::system_update_group::fixed_update));
    ASSERT_TRUE(world.add_system<record_second_system>(nori::ecs::system_update_group::fixed_update));
    world.set_time_scale(2.0f);

    world.update(0.125f);

    EXPECT_FLOAT_EQ(log->first_delta, 0.125f);
    EXPECT_FLOAT_EQ(log->second_delta, 0.125f);
    const std::vector<float> expected_unscaled_deltas{0.0625f, 0.0625f, 0.0625f, 0.0625f};
    EXPECT_EQ(log->unscaled_deltas, expected_unscaled_deltas);
}

TEST(system_scheduler_test, scaled_frame_time_controls_when_fixed_ticks_run)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);
    EXPECT_FLOAT_EQ(world.time_scale(), 1.0f);

    world.set_time_scale(0.5f);
    world.update(0.125f);
    EXPECT_EQ(log->calls, "pfq");
    world.set_time_scale(2.0f);
    world.update(0.125f);
    EXPECT_EQ(log->calls, "pfqpababfq");
}

TEST(system_scheduler_test, pauses_fixed_updates_and_preserves_backlog_until_resumed)
{
    nori::ecs::world world{{8, 1, nori::ecs::fixed_update_backlog_policy::preserve}};
    add_frame_and_fixed_systems(world);
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);

    world.update(0.3125f);
    EXPECT_EQ(log->calls, "pabfq");

    log->calls.clear();
    log->unscaled_deltas.clear();
    world.set_time_scale(0.0f);
    world.update(0.5f);
    EXPECT_EQ(log->calls, "pfq");
    EXPECT_FLOAT_EQ(log->pre_delta, 0.0f);
    EXPECT_FLOAT_EQ(log->frame_delta, 0.0f);
    EXPECT_FLOAT_EQ(log->post_delta, 0.0f);
    EXPECT_EQ(log->unscaled_deltas, std::vector<float>(3, 0.5f));

    log->unscaled_deltas.clear();
    world.set_time_scale(1.0f);
    world.update(0.0f);
    EXPECT_EQ(log->calls, "pfqpabfq");
    const std::vector<float> expected_unscaled_deltas{0.0f, 0.125f, 0.125f, 0.0f, 0.0f};
    EXPECT_EQ(log->unscaled_deltas, expected_unscaled_deltas);
    world.update(0.0f);
    EXPECT_EQ(log->calls, "pfqpabfqpfq");
    world.update(0.0625f);
    EXPECT_EQ(log->calls, "pfqpabfqpfqpabfq");
}

TEST(system_scheduler_test, applies_time_scale_changes_on_the_next_frame)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    ASSERT_TRUE(world.add_system<change_time_scale_system>(nori::ecs::system_update_group::pre_update));
    add_frame_and_fixed_systems(world);
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);

    world.update(0.125f);
    EXPECT_FLOAT_EQ(world.time_scale(), 0.5f);
    EXPECT_EQ(log->calls, "pabfq");
    EXPECT_FLOAT_EQ(log->frame_delta, 0.125f);
    EXPECT_FLOAT_EQ(log->post_delta, 0.125f);

    world.update(0.125f);
    EXPECT_EQ(log->calls, "pabfqpfq");
    EXPECT_FLOAT_EQ(log->frame_delta, 0.0625f);
}

TEST(system_scheduler_test, changing_one_world_time_scale_leaves_other_worlds_unchanged)
{
    nori::ecs::world world;
    nori::ecs::world other_world;
    ASSERT_TRUE(world.add_system<change_time_scale_system>(nori::ecs::system_update_group::pre_update));

    world.update(0.0f);

    EXPECT_FLOAT_EQ(world.time_scale(), 0.5f);
    EXPECT_FLOAT_EQ(other_world.time_scale(), 1.0f);
}

TEST(system_scheduler_test, runs_one_fixed_tick_per_supplied_server_step)
{
    nori::ecs::world world{{60, 1, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);

    constexpr float delta_seconds{1.0f / 60.0f};
    world.update(delta_seconds);
    world.update(delta_seconds);
    world.update(0.0f);

    EXPECT_EQ(log->calls, "pabfqpabfqpfq");
    EXPECT_FLOAT_EQ(log->first_delta, delta_seconds);
}

TEST(system_scheduler_test, caps_fixed_ticks_and_preserves_or_discards_whole_tick_backlog)
{
    nori::ecs::world preserving_world{{8, 2, nori::ecs::fixed_update_backlog_policy::preserve}};
    nori::ecs::world discarding_world{{8, 2, nori::ecs::fixed_update_backlog_policy::discard}};
    update_log* const preserving_log{preserving_world.add<update_log>(preserving_world.create())};
    update_log* const discarding_log{discarding_world.add<update_log>(discarding_world.create())};
    ASSERT_NE(preserving_log, nullptr);
    ASSERT_NE(discarding_log, nullptr);
    add_frame_and_fixed_systems(preserving_world);
    add_frame_and_fixed_systems(discarding_world);

    preserving_world.update(0.6875f);
    discarding_world.update(0.6875f);
    EXPECT_EQ(preserving_log->calls, "pababfq");
    EXPECT_EQ(discarding_log->calls, "pababfq");

    preserving_world.update(0.0f);
    discarding_world.update(0.0f);
    EXPECT_EQ(preserving_log->calls, "pababfqpababfq");
    EXPECT_EQ(discarding_log->calls, "pababfqpfq");

    preserving_world.update(0.0625f);
    discarding_world.update(0.0625f);
    EXPECT_EQ(preserving_log->calls, "pababfqpababfqpababfq");
    EXPECT_EQ(discarding_log->calls, "pababfqpfqpabfq");
}

TEST(system_scheduler_test, ignores_invalid_deltas_without_corrupting_accumulated_time)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);

    world.update(0.0625f);
    world.update(-1.0f);
    world.update(std::numeric_limits<float>::infinity());
    world.update(std::numeric_limits<float>::quiet_NaN());
    world.set_time_scale(2.0f);
    world.update(std::numeric_limits<float>::max());
    world.set_time_scale(1.0f);
    world.update(0.0625f);

    EXPECT_EQ(log->calls, "pfqpabfq");
}

TEST(system_scheduler_test, keeps_system_instance_state_per_world)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    update_log* const first_log{first_world.add<update_log>(first_world.create())};
    update_log* const second_log{second_world.add<update_log>(second_world.create())};
    ASSERT_NE(first_log, nullptr);
    ASSERT_NE(second_log, nullptr);

    ASSERT_TRUE(first_world.add_system<record_frame_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(second_world.add_system<record_frame_system>(nori::ecs::system_update_group::update));

    first_world.update(0.0f);
    second_world.update(0.0f);
    first_world.update(0.0f);

    EXPECT_EQ(first_log->frame_updates, 2);
    EXPECT_EQ(second_log->frame_updates, 1);
    EXPECT_EQ(first_log->frame_world, &first_world);
    EXPECT_EQ(second_log->frame_world, &second_world);
}

template <typename System>
concept can_add_system = requires(nori::ecs::world& w) {
    w.add_system<System>(nori::ecs::system_update_group::update);
};

template <typename System>
concept can_set_system_enabled = requires(nori::ecs::world& w) {
    w.set_system_enabled<System>(false);
};

static_assert(can_add_system<record_frame_system>);
static_assert(can_set_system_enabled<record_frame_system>);
static_assert(!can_add_system<const record_frame_system>);
static_assert(!can_set_system_enabled<const record_frame_system>);

template <int Tag>
class dynamic_added_system final : public nori::ecs::system
{
public:
    void update(const nori::ecs::system_update_context& context) override
    {
        if (int* const count{context.owner.find_singleton<int>()})
        {
            ++(*count);
        }
    }
};

class add_systems_during_update_system final : public nori::ecs::system
{
public:
    add_systems_during_update_system() :
        added_{false}
    {
    }

    void update(const nori::ecs::system_update_context& context) override
    {
        if (added_)
        {
            return;
        }
        added_ = true;
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<0>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<1>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<2>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<3>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<4>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<5>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<6>>(nori::ecs::system_update_group::update));
        EXPECT_TRUE(context.owner.add_system<dynamic_added_system<7>>(nori::ecs::system_update_group::update));
    }

private:
    bool added_;
};

TEST(system_scheduler_test, activation_rejects_an_unregistered_system_type)
{
    nori::ecs::world world;
    ASSERT_TRUE(world.add_system<record_frame_system>(nori::ecs::system_update_group::update));

    EXPECT_FALSE(world.set_system_enabled<unregistered_system>(false));
}

TEST(system_scheduler_test, disabling_a_system_affects_only_its_world_until_reenabled)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    update_log* const first_log{first_world.add<update_log>(first_world.create())};
    update_log* const second_log{second_world.add<update_log>(second_world.create())};
    ASSERT_NE(first_log, nullptr);
    ASSERT_NE(second_log, nullptr);
    ASSERT_TRUE(first_world.add_system<record_frame_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(second_world.add_system<record_frame_system>(nori::ecs::system_update_group::update));

    ASSERT_TRUE(first_world.set_system_enabled<record_frame_system>(false));
    EXPECT_TRUE(first_world.set_system_enabled<record_frame_system>(false));

    first_world.update(0.0f);
    second_world.update(0.0f);

    EXPECT_TRUE(first_log->calls.empty());
    EXPECT_EQ(second_log->frame_updates, 1);

    ASSERT_TRUE(first_world.set_system_enabled<record_frame_system>(true));
    first_world.update(0.0f);

    EXPECT_EQ(first_log->frame_updates, 1);
}

TEST(system_scheduler_test, runs_update_systems_in_registration_order)
{
    nori::ecs::world world;
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    ASSERT_TRUE(world.add_system<record_frame_first_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<record_frame_second_system>(nori::ecs::system_update_group::update));

    world.update(0.0f);

    EXPECT_EQ(log->frame_calls, "xy");
}

TEST(system_scheduler_test, applies_activation_changes_before_the_next_system_call)
{
    nori::ecs::world world;
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    frame_system_activation* const activation{world.add_singleton<frame_system_activation>()};
    ASSERT_NE(activation, nullptr);
    ASSERT_TRUE(world.add_system<record_frame_first_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<record_frame_second_system>(nori::ecs::system_update_group::update));

    world.update(0.0f);

    EXPECT_TRUE(activation->applied);
    EXPECT_EQ(log->frame_calls, "x");

    activation->enabled = true;
    activation->applied = false;
    world.update(0.0f);

    EXPECT_TRUE(activation->applied);
    EXPECT_EQ(log->frame_calls, "xxy");
}

TEST(system_scheduler_test, ignores_invalid_time_scales)
{
    nori::ecs::world world{{8, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);

    world.set_time_scale(0.5f);
    EXPECT_FLOAT_EQ(world.time_scale(), 0.5f);

    world.set_time_scale(-1.0f);
    world.set_time_scale(std::numeric_limits<float>::quiet_NaN());
    world.set_time_scale(std::numeric_limits<float>::infinity());
    world.set_time_scale(-std::numeric_limits<float>::infinity());
    EXPECT_FLOAT_EQ(world.time_scale(), 0.5f);

    world.update(0.25f);
    EXPECT_EQ(log->calls, "pabfq");
}

TEST(system_scheduler_test, skips_fixed_updates_safely_when_hz_is_zero)
{
    nori::ecs::world world{{0, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);

    world.update(0.5f);
    EXPECT_EQ(log->calls, "pfq");
    EXPECT_FLOAT_EQ(log->update_alpha, 0.0f);
    EXPECT_FLOAT_EQ(log->post_alpha, 0.0f);
}

TEST(system_scheduler_test, computes_and_clamps_fixed_alpha_across_phases)
{
    nori::ecs::world world{{8, 1, nori::ecs::fixed_update_backlog_policy::preserve}};
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);
    add_frame_and_fixed_systems(world);

    world.update(0.0625f);
    EXPECT_FLOAT_EQ(log->pre_alpha, 0.0f);
    EXPECT_FLOAT_EQ(log->update_alpha, 0.5f);
    EXPECT_FLOAT_EQ(log->post_alpha, 0.5f);

    world.set_time_scale(0.0f);
    world.update(0.25f);
    EXPECT_FLOAT_EQ(log->update_alpha, 0.5f);

    world.set_time_scale(1.0f);
    world.update(0.0625f);
    EXPECT_FLOAT_EQ(log->fixed_alpha, 0.0f);
    EXPECT_FLOAT_EQ(log->update_alpha, 0.0f);

    world.update(0.3125f);
    EXPECT_FLOAT_EQ(log->update_alpha, 1.0f);
    EXPECT_FLOAT_EQ(log->post_alpha, 1.0f);
}

TEST(system_scheduler_test, defers_systems_added_to_the_same_group_until_the_next_frame)
{
    nori::ecs::world world;
    int* const count{world.add_singleton<int>(0)};
    ASSERT_NE(count, nullptr);
    ASSERT_TRUE(world.add_system<add_systems_during_update_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<record_frame_second_system>(nori::ecs::system_update_group::update));
    update_log* const log{world.add<update_log>(world.create())};
    ASSERT_NE(log, nullptr);

    world.update(0.0f);
    EXPECT_EQ(*count, 0);
    EXPECT_EQ(log->frame_calls, "y");

    world.update(0.0f);
    EXPECT_EQ(*count, 8);
    EXPECT_EQ(log->frame_calls, "yy");
}

TEST(system_scheduler_test, checks_system_registration_with_has_system)
{
    nori::ecs::world world;
    const nori::ecs::world& view{world};
    EXPECT_FALSE(view.has_system<unregistered_system>());

    ASSERT_TRUE(world.add_system<unregistered_system>(nori::ecs::system_update_group::update));
    EXPECT_TRUE(view.has_system<unregistered_system>());
    EXPECT_TRUE(world.has_system<unregistered_system>());

    ASSERT_TRUE(world.set_system_enabled<unregistered_system>(false));
    EXPECT_TRUE(view.has_system<unregistered_system>());

    world.clear();
    EXPECT_TRUE(view.has_system<unregistered_system>());
}

TEST(system_scheduler_test, flushes_context_commands_at_end_of_each_update_group_and_fixed_tick)
{
    nori::ecs::world world{{10, 4, nori::ecs::fixed_update_backlog_policy::preserve}};
    command_group_log* const log{world.add<command_group_log>(world.create())};
    ASSERT_NE(log, nullptr);

    ASSERT_TRUE(world.add_system<pre_queue_system>(nori::ecs::system_update_group::pre_update));
    ASSERT_TRUE(world.add_system<fixed_queue_system>(nori::ecs::system_update_group::fixed_update));
    ASSERT_TRUE(world.add_system<update_queue_producer_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<update_queue_observer_system>(nori::ecs::system_update_group::update));
    ASSERT_TRUE(world.add_system<post_queue_observer_system>(nori::ecs::system_update_group::post_update));

    world.update(0.25f);

    ASSERT_EQ(log->fixed_tick_counts.size(), 2u);
    EXPECT_EQ(log->fixed_tick_counts[0], 1u);
    EXPECT_EQ(log->fixed_tick_counts[1], 2u);
    EXPECT_EQ(log->pre_count, 3u);
    EXPECT_EQ(log->update_same_group_count, 3u);
    EXPECT_EQ(log->post_count, 4u);
}
} // namespace
