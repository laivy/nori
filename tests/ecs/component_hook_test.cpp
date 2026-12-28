#include <array>
#include <concepts>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/ecs.hpp>
#include <nori/ecs/schedule.hpp>

namespace
{
struct hook_position
{
    int x;
    int y;
};

struct hook_velocity
{
    int dx;
    int dy;
};

struct hook_tag
{
};

struct hook_move_only
{
    std::unique_ptr<int> resource;
};

struct alignas(64) hook_aligned_body
{
    int id;
    std::array<int, 15> padding;
};

static_assert(!std::same_as<nori::ecs::component_hook_handle<hook_position>, nori::ecs::component_hook_handle<hook_velocity>>);

struct hook_listener
{
    void on_position_added(const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        ++count;
        last_x = ctx.component.x;
    }

    int count;
    int last_x;
};

class hook_command_system final : public nori::ecs::system
{
public:
    hook_command_system() :
        target_{},
        step_{0}
    {
    }

    void run(const nori::ecs::system_context& context) override
    {
        ++step_;
        if (step_ == 1)
        {
            context.commands.create().add<hook_position>(10, 20);
        }
        else if (step_ == 2)
        {
            context.owner.each<hook_position>([&](nori::ecs::entity e, hook_position&)
            {
                target_ = e;
            });
            context.commands.set<hook_position>(target_, 30, 40);
        }
        else if (step_ == 3)
        {
            context.commands.remove<hook_position>(target_);
        }
    }

private:
    nori::ecs::entity target_;
    int step_;
};

TEST(component_hook_test, on_add_fires_only_when_newly_added_and_allows_mutation)
{
    nori::ecs::world world;
    int add_calls{0};
    nori::ecs::entity observed{};
    hook_position* context_ptr{nullptr};
    hook_position* found_ptr{nullptr};

    const nori::ecs::component_hook_handle<hook_position> handle{world.on_add<hook_position>([&add_calls, &observed, &context_ptr, &found_ptr](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        ++add_calls;
        observed = ctx.target;
        context_ptr = &ctx.component;
        found_ptr = ctx.owner.find<hook_position>(ctx.target);
        ctx.component.x += 5;
    })};
    EXPECT_TRUE(handle);

    const nori::ecs::entity e{world.create()};
    hook_position* const added{world.add<hook_position>(e, 10, 20)};
    ASSERT_NE(added, nullptr);
    EXPECT_EQ(add_calls, 1);
    EXPECT_EQ(observed, e);
    EXPECT_EQ(context_ptr, added);
    EXPECT_EQ(found_ptr, added);
    EXPECT_EQ(added->x, 15);
    EXPECT_EQ(added->y, 20);

    EXPECT_EQ(world.add<hook_position>(e, 99, 99), nullptr);
    EXPECT_EQ(add_calls, 1);

    const nori::ecs::entity invalid{};
    EXPECT_EQ(world.add<hook_position>(invalid, 1, 2), nullptr);
    EXPECT_EQ(add_calls, 1);
}

TEST(component_hook_test, set_fires_on_add_when_absent_and_on_set_only_when_overwriting)
{
    nori::ecs::world world;
    std::vector<std::string> events;
    int last_set_x{0};

    world.on_add<hook_position>([&events](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        events.push_back("add:" + std::to_string(ctx.component.x));
    });
    world.on_set<hook_position>([&last_set_x, &events](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        last_set_x = ctx.component.x;
        events.push_back("set:" + std::to_string(ctx.component.x));
    });

    const nori::ecs::entity e{world.create()};
    ASSERT_NE(world.set<hook_position>(e, 7, 8), nullptr);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0], "add:7");

    ASSERT_NE(world.set<hook_position>(e, 42, 84), nullptr);
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[1], "set:42");
    EXPECT_EQ(last_set_x, 42);

    const nori::ecs::entity e2{world.create()};
    ASSERT_NE(world.add<hook_position>(e2, 3, 4), nullptr);
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[2], "add:3");
}

TEST(component_hook_test, on_remove_fires_before_destruction_on_remove_and_destroy)
{
    nori::ecs::world world;
    std::vector<std::pair<nori::ecs::entity, int>> removed_positions;
    int sibling_dx{0};
    bool has_during_remove{false};

    world.on_remove<hook_position>([&has_during_remove, &sibling_dx, &removed_positions](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        has_during_remove = ctx.owner.has<hook_position>(ctx.target);
        if (const hook_velocity* const vel{ctx.owner.find<hook_velocity>(ctx.target)})
        {
            sibling_dx = vel->dx;
        }
        removed_positions.emplace_back(ctx.target, ctx.component.x);
    });

    int removed_velocities{0};
    world.on_remove<hook_velocity>([&removed_velocities](const nori::ecs::component_hook_context<hook_velocity>&)
    {
        ++removed_velocities;
    });

    const nori::ecs::entity e1{world.create()};
    world.add<hook_position>(e1, 11, 22);
    world.add<hook_velocity>(e1, 33, 44);

    EXPECT_TRUE(world.remove<hook_position>(e1));
    EXPECT_FALSE(world.remove<hook_position>(e1));
    EXPECT_FALSE(world.has<hook_position>(e1));
    EXPECT_TRUE(has_during_remove);
    EXPECT_EQ(sibling_dx, 33);
    ASSERT_EQ(removed_positions.size(), 1u);
    EXPECT_EQ(removed_positions[0].first, e1);
    EXPECT_EQ(removed_positions[0].second, 11);
    EXPECT_EQ(removed_velocities, 0);

    const nori::ecs::entity e2{world.create()};
    world.add<hook_position>(e2, 55, 66);
    world.add<hook_velocity>(e2, 77, 88);

    sibling_dx = 0;
    EXPECT_TRUE(world.destroy(e2));
    EXPECT_FALSE(world.is_valid(e2));
    EXPECT_EQ(removed_velocities, 1);
    EXPECT_EQ(sibling_dx, 77);
    ASSERT_EQ(removed_positions.size(), 2u);
    EXPECT_EQ(removed_positions[1].first, e2);
    EXPECT_EQ(removed_positions[1].second, 55);

    EXPECT_TRUE(world.destroy(e1));
    EXPECT_EQ(removed_velocities, 2);
}

TEST(component_hook_test, clear_fires_on_remove_for_all_live_entities_and_preserves_hooks)
{
    nori::ecs::world world;
    std::vector<int> cleared_values;
    int add_after_clear{0};

    world.on_add<hook_position>([&add_after_clear](const nori::ecs::component_hook_context<hook_position>&)
    {
        ++add_after_clear;
    });
    world.on_remove<hook_position>([&cleared_values](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        EXPECT_TRUE(ctx.owner.is_valid(ctx.target));
        EXPECT_TRUE(ctx.owner.has<hook_position>(ctx.target));
        cleared_values.push_back(ctx.component.x);
    });

    const nori::ecs::entity e1{world.create()};
    const nori::ecs::entity e2{world.create()};
    world.add<hook_position>(e1, 100, 0);
    world.add<hook_position>(e2, 200, 0);
    add_after_clear = 0;

    world.clear();

    EXPECT_EQ(world.entity_count(), 0u);
    ASSERT_EQ(cleared_values.size(), 2u);
    EXPECT_EQ(cleared_values[0], 200);
    EXPECT_EQ(cleared_values[1], 100);

    const nori::ecs::entity e3{world.create()};
    world.add<hook_position>(e3, 300, 0);
    EXPECT_EQ(add_after_clear, 1);

    world.clear();
    ASSERT_EQ(cleared_values.size(), 3u);
    EXPECT_EQ(cleared_values[2], 300);
}

TEST(component_hook_test, world_destructor_does_not_invoke_on_remove_hooks)
{
    int remove_calls{0};
    {
        nori::ecs::world world;
        world.on_remove<hook_position>([&remove_calls](const nori::ecs::component_hook_context<hook_position>&)
        {
            ++remove_calls;
        });

        const nori::ecs::entity e{world.create()};
        world.add<hook_position>(e, 1, 2);
    }

    EXPECT_EQ(remove_calls, 0);
}

TEST(component_hook_test, supports_multiple_listeners_member_binding_and_unsubscribe)
{
    nori::ecs::world world;
    std::vector<int> order;
    hook_listener listener{0, 0};

    EXPECT_FALSE(world.remove_on_add<hook_position>(nori::ecs::component_hook_handle<hook_position>{}));
    EXPECT_FALSE(world.remove_on_set<hook_position>(nori::ecs::component_hook_handle<hook_position>{}));
    EXPECT_FALSE(world.remove_on_remove<hook_position>(nori::ecs::component_hook_handle<hook_position>{}));
    const nori::ecs::component_hook_handle<hook_position> h1{world.on_add<hook_position>([&order](const nori::ecs::component_hook_context<hook_position>&)
    {
        order.push_back(1);
    })};
    const nori::ecs::component_hook_handle<hook_position> h2{world.on_add<hook_position>(&listener, &hook_listener::on_position_added)};
    const nori::ecs::component_hook_handle<hook_position> h3{world.on_add<hook_position>([&order](const nori::ecs::component_hook_context<hook_position>&)
    {
        order.push_back(3);
    })};

    const nori::ecs::entity e1{world.create()};
    world.add<hook_position>(e1, 12, 34);
    ASSERT_EQ(order.size(), 2u);
    EXPECT_EQ(order[0], 1);
    EXPECT_EQ(order[1], 3);
    EXPECT_EQ(listener.count, 1);
    EXPECT_EQ(listener.last_x, 12);

    EXPECT_TRUE(world.remove_on_add<hook_position>(h2));
    EXPECT_FALSE(world.remove_on_add<hook_position>(h2));
    EXPECT_TRUE(world.remove_on_add<hook_position>(h1));
    EXPECT_TRUE(world.remove_on_add<hook_position>(h3));
    EXPECT_FALSE(world.remove_on_add<hook_position>(h3));

    const nori::ecs::entity e2{world.create()};
    world.add<hook_position>(e2, 56, 78);
    EXPECT_EQ(order.size(), 2u);
    EXPECT_EQ(listener.count, 1);
}

TEST(component_hook_test, supports_empty_tag_move_only_and_over_aligned_components)
{
    nori::ecs::world world;
    int tag_adds{0};
    int tag_sets{0};
    int tag_removes{0};

    world.on_add<hook_tag>([&tag_adds](const nori::ecs::component_hook_context<hook_tag>&)
    {
        ++tag_adds;
    });
    world.on_set<hook_tag>([&tag_sets](const nori::ecs::component_hook_context<hook_tag>&)
    {
        ++tag_sets;
    });
    world.on_remove<hook_tag>([&tag_removes](const nori::ecs::component_hook_context<hook_tag>&)
    {
        ++tag_removes;
    });

    int moved_value_on_add{0};
    int moved_value_on_set{0};
    int moved_value_on_remove{0};
    world.on_add<hook_move_only>([&moved_value_on_add](const nori::ecs::component_hook_context<hook_move_only>& ctx)
    {
        moved_value_on_add = *ctx.component.resource;
    });
    world.on_set<hook_move_only>([&moved_value_on_set](const nori::ecs::component_hook_context<hook_move_only>& ctx)
    {
        moved_value_on_set = *ctx.component.resource;
    });
    world.on_remove<hook_move_only>([&moved_value_on_remove](const nori::ecs::component_hook_context<hook_move_only>& ctx)
    {
        moved_value_on_remove = *ctx.component.resource;
    });

    int aligned_id_on_remove{0};
    world.on_remove<hook_aligned_body>([&aligned_id_on_remove](const nori::ecs::component_hook_context<hook_aligned_body>& ctx)
    {
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(&ctx.component) % 64u, 0u);
        aligned_id_on_remove = ctx.component.id;
    });

    const nori::ecs::entity e{world.create()};
    world.add<hook_tag>(e);
    world.set<hook_tag>(e);
    world.remove<hook_tag>(e);
    EXPECT_EQ(tag_adds, 1);
    EXPECT_EQ(tag_sets, 1);
    EXPECT_EQ(tag_removes, 1);

    world.add<hook_move_only>(e, std::make_unique<int>(10));
    world.set<hook_move_only>(e, std::make_unique<int>(20));
    world.add<hook_aligned_body>(e, 77, std::array<int, 15>{});
    world.destroy(e);

    EXPECT_EQ(moved_value_on_add, 10);
    EXPECT_EQ(moved_value_on_set, 20);
    EXPECT_EQ(moved_value_on_remove, 20);
    EXPECT_EQ(aligned_id_on_remove, 77);
}

TEST(component_hook_test, command_buffer_flush_and_system_update_trigger_hooks)
{
    nori::ecs::world world;
    std::vector<std::string> log;

    world.on_add<hook_position>([&log](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        log.push_back("add:" + std::to_string(ctx.component.x));
    });
    world.on_set<hook_position>([&log](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        log.push_back("set:" + std::to_string(ctx.component.x));
    });
    world.on_remove<hook_position>([&log](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        log.push_back("remove:" + std::to_string(ctx.component.x));
    });

    nori::ecs::schedule schedule;
    ASSERT_TRUE(schedule.add_system<hook_command_system>());
    schedule.run(world);
    schedule.run(world);
    schedule.run(world);

    ASSERT_EQ(log.size(), 3u);
    EXPECT_EQ(log[0], "add:10");
    EXPECT_EQ(log[1], "set:30");
    EXPECT_EQ(log[2], "remove:30");

    nori::ecs::command_buffer commands;
    const nori::ecs::entity e{world.create()};
    commands.add<hook_position>(e, 77, 88);
    commands.set<hook_position>(e, 99, 100);
    commands.destroy(e);
    commands.flush(world);

    ASSERT_EQ(log.size(), 6u);
    EXPECT_EQ(log[3], "add:77");
    EXPECT_EQ(log[4], "set:99");
    EXPECT_EQ(log[5], "remove:99");
}

TEST(component_hook_test, hooks_can_queue_component_removal_and_entity_destruction)
{
    nori::ecs::world world;
    nori::ecs::command_buffer commands;
    world.on_add<hook_position>([&commands](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        commands.remove<hook_position>(ctx.target);
    });
    world.on_remove<hook_position>([&commands](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        commands.destroy(ctx.target);
        EXPECT_TRUE(ctx.owner.is_valid(ctx.target));
        EXPECT_EQ(ctx.owner.find<hook_position>(ctx.target), &ctx.component);
    });

    const nori::ecs::entity target{world.create()};
    ASSERT_NE(world.add<hook_position>(target, 1, 2), nullptr);
    EXPECT_TRUE(world.has<hook_position>(target));

    commands.flush(world);
    EXPECT_FALSE(world.is_valid(target));
    EXPECT_TRUE(commands.empty());
}

TEST(component_hook_test, hook_can_unsubscribe_itself_and_register_new_listener_during_broadcast)
{
    nori::ecs::world world;
    int first_calls{0};
    int second_calls{0};
    nori::ecs::component_hook_handle<hook_position> first_handle{};

    first_handle = world.on_add<hook_position>([&first_calls, &first_handle, &second_calls](const nori::ecs::component_hook_context<hook_position>& ctx)
    {
        ++first_calls;
        EXPECT_TRUE(ctx.owner.remove_on_add<hook_position>(first_handle));
        ctx.owner.on_add<hook_position>([&second_calls](const nori::ecs::component_hook_context<hook_position>&)
        {
            ++second_calls;
        });
    });

    const nori::ecs::entity e1{world.create()};
    world.add<hook_position>(e1, 1, 1);
    EXPECT_EQ(first_calls, 1);
    EXPECT_EQ(second_calls, 0);

    const nori::ecs::entity e2{world.create()};
    world.add<hook_position>(e2, 2, 2);
    EXPECT_EQ(first_calls, 1);
    EXPECT_EQ(second_calls, 1);
}
} // namespace
