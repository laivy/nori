#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/ecs.hpp>

namespace
{
struct position
{
    int x;
};

struct velocity
{
    int x;
};

struct marker_tag
{
};

struct tracked_resource
{
    ~tracked_resource()
    {
        ++destructions;
    }

    int& destructions;
};

struct ownership
{
    std::unique_ptr<tracked_resource> resource;
};

struct alignas(64) aligned_component
{
    int value;
    std::array<int, 15> padding;
};

static_assert(!std::is_copy_constructible_v<nori::ecs::command_buffer>);
static_assert(!std::is_copy_assignable_v<nori::ecs::command_buffer>);
static_assert(std::is_nothrow_move_constructible_v<nori::ecs::command_buffer>);
static_assert(std::is_nothrow_move_assignable_v<nori::ecs::command_buffer>);

TEST(command_buffer_test, records_and_flushes_create_add_set_remove_and_destroy_in_order)
{
    nori::ecs::world world;
    nori::ecs::command_buffer commands;
    EXPECT_TRUE(commands.empty());

    const nori::ecs::entity existing_a{world.create()};
    const nori::ecs::entity existing_b{world.create()};
    const nori::ecs::entity stale{world.create()};
    ASSERT_TRUE(world.destroy(stale));

    ASSERT_NE(world.add<position>(existing_a, 10), nullptr);
    ASSERT_NE(world.add<velocity>(existing_a, 2), nullptr);
    ASSERT_NE(world.add<position>(existing_b, 20), nullptr);
    ASSERT_NE(world.add<velocity>(existing_b, 3), nullptr);

    world.view<position, const velocity>().each([&](nori::ecs::entity handle, const position& pos, const velocity& vel)
    {
        if (handle == existing_a)
        {
            commands.destroy(existing_b);
            commands.set<position>(handle, pos.x + vel.x);
            commands.remove<velocity>(handle);
            commands.create()
                .add<position>(pos.x * 10)
                .set<velocity>(vel.x * 10);
        }
    });

    nori::ecs::command_buffer::entity_builder spawned_a{commands.create()};
    nori::ecs::command_buffer::entity_builder spawned_b{commands.create()};
    spawned_a.add<position>(100);
    spawned_b.set<position>(200);
    spawned_a.set<velocity>(11);
    spawned_b.add<marker_tag>();

    commands.add<position>(stale, 999);
    commands.set<position>(nori::ecs::entity{}, 999);
    commands.remove<position>(stale);
    commands.destroy(stale);

    EXPECT_FALSE(commands.empty());
    EXPECT_EQ(world.entity_count(), 2u);
    EXPECT_TRUE(world.is_valid(existing_b));
    EXPECT_TRUE(world.has<velocity>(existing_a));

    commands.flush(world);

    EXPECT_TRUE(commands.empty());
    EXPECT_FALSE(world.is_valid(existing_b));
    EXPECT_TRUE(world.is_valid(existing_a));
    ASSERT_NE(world.find<position>(existing_a), nullptr);
    EXPECT_EQ(world.find<position>(existing_a)->x, 12);
    EXPECT_FALSE(world.has<velocity>(existing_a));
    EXPECT_EQ(world.entity_count(), 4u);

    std::vector<int> spawned_positions;
    world.view<const position, const velocity>().each([&](const position& pos, const velocity& vel)
    {
        spawned_positions.push_back(pos.x + vel.x);
    });
    std::ranges::sort(spawned_positions);
    EXPECT_EQ(spawned_positions, (std::vector<int>{111, 120}));

    std::size_t tagged_count{};
    world.view<const position>().with<marker_tag>().each([&](const position& pos)
    {
        ++tagged_count;
        EXPECT_EQ(pos.x, 200);
    });
    EXPECT_EQ(tagged_count, 1u);
}

TEST(command_buffer_test, handles_move_only_over_aligned_tags_and_large_batches_across_chunks)
{
    nori::ecs::world world;
    int destructions{};

    {
        nori::ecs::command_buffer discarded;
        const nori::ecs::entity temp{world.create()};
        discarded.add<ownership>(temp, std::make_unique<tracked_resource>(destructions));
        discarded.create().add<ownership>(std::make_unique<tracked_resource>(destructions));
        EXPECT_EQ(destructions, 0);
        discarded.clear();
        EXPECT_TRUE(discarded.empty());
        EXPECT_EQ(destructions, 2);

        discarded.add<ownership>(temp, std::make_unique<tracked_resource>(destructions));
    }
    EXPECT_EQ(destructions, 3);

    nori::ecs::command_buffer commands;
    for (int i{0}; i < 250; ++i)
    {
        commands.create()
            .add<aligned_component>(i)
            .add<ownership>(std::make_unique<tracked_resource>(destructions))
            .add<marker_tag>();
    }

    nori::ecs::command_buffer moved_commands{std::move(commands)};
    EXPECT_TRUE(commands.empty());
    EXPECT_FALSE(moved_commands.empty());

    nori::ecs::command_buffer target_commands;
    target_commands.create().add<ownership>(std::make_unique<tracked_resource>(destructions));
    target_commands = std::move(moved_commands);
    EXPECT_EQ(destructions, 4);

    target_commands.flush(world);
    EXPECT_TRUE(target_commands.empty());
    EXPECT_EQ(destructions, 4);

    std::size_t count{};
    world.view<const aligned_component, const ownership>().with<marker_tag>().each([&](const aligned_component& aligned, const ownership& owned)
    {
        EXPECT_EQ(reinterpret_cast<std::uintptr_t>(std::addressof(aligned)) % 64, 0u);
        ASSERT_NE(owned.resource, nullptr);
        ++count;
    });
    EXPECT_EQ(count, 250u);

    world.clear();
    EXPECT_EQ(destructions, 254);

    // Buffer reuse after the previous flush
    const nori::ecs::entity reusable{world.create()};
    target_commands.set<position>(reusable, 42);
    target_commands.flush(world);
    ASSERT_NE(world.find<position>(reusable), nullptr);
    EXPECT_EQ(world.find<position>(reusable)->x, 42);
}

TEST(command_buffer_test, executes_defer_callbacks_in_fifo_order_and_supports_reentrant_flushing)
{
    nori::ecs::world world;
    nori::ecs::command_buffer commands;
    const nori::ecs::entity victim{world.create()};
    ASSERT_NE(world.add<position>(victim, 7), nullptr);

    std::vector<int> trace;
    bool saw_victim_alive_in_defer{};
    std::size_t count_before_destroy{};
    nori::ecs::entity deferred_spawn{};

    commands.create().add<position>(10);
    commands.defer([&trace, &saw_victim_alive_in_defer, victim, &count_before_destroy, &deferred_spawn](nori::ecs::world& target)
    {
        trace.push_back(1);
        saw_victim_alive_in_defer = target.is_valid(victim);
        count_before_destroy = target.entity_count();
        deferred_spawn = target.create();
        target.add<position>(deferred_spawn, 50);
    });
    commands.destroy(victim);
    commands.defer([&trace, victim, &deferred_spawn, &commands](nori::ecs::world& target)
    {
        trace.push_back(2);
        EXPECT_FALSE(target.is_valid(victim));
        EXPECT_TRUE(target.is_valid(deferred_spawn));
        commands.create().add<position>(90);
    });

    commands.flush(world);
    EXPECT_TRUE(commands.empty());
    EXPECT_TRUE(saw_victim_alive_in_defer);
    EXPECT_EQ(count_before_destroy, 2u);
    ASSERT_EQ(trace.size(), 2u);
    EXPECT_EQ(trace[0], 1);
    EXPECT_EQ(trace[1], 2);
    EXPECT_FALSE(world.is_valid(victim));
    EXPECT_EQ(world.entity_count(), 3u);

    int destructions{};
    {
        nori::ecs::command_buffer captured;
        auto resource{std::make_unique<tracked_resource>(destructions)};
        captured.defer([owned = std::move(resource)](nori::ecs::world&)
        {
            EXPECT_NE(owned, nullptr);
        });
        EXPECT_EQ(destructions, 0);
    }
    EXPECT_EQ(destructions, 1);
}
} // namespace
