#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <tuple>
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

struct tracked_resource
{
    int& destructions;

    ~tracked_resource()
    {
        ++destructions;
    }
};

struct ownership
{
    std::unique_ptr<tracked_resource> resource;
};

struct non_movable_singleton
{
    explicit non_movable_singleton(int& destructions_ref) :
        destructions{destructions_ref}
    {
    }

    ~non_movable_singleton()
    {
        ++destructions;
    }

    non_movable_singleton(const non_movable_singleton&) = delete;
    non_movable_singleton(non_movable_singleton&&) = delete;
    non_movable_singleton& operator=(const non_movable_singleton&) = delete;
    non_movable_singleton& operator=(non_movable_singleton&&) = delete;

    int& destructions;
};

struct marker_tag
{
};

struct tag_with_ctor
{
    tag_with_ctor() = default;

    explicit tag_with_ctor(int& flag)
    {
        flag = 1;
    }
};

struct empty_with_dtor
{
    inline static int destructions{};

    empty_with_dtor() noexcept = default;
    empty_with_dtor(empty_with_dtor&&) noexcept = default;
    empty_with_dtor& operator=(empty_with_dtor&&) noexcept = default;

    ~empty_with_dtor() noexcept
    {
        ++destructions;
    }
};

static_assert(std::is_empty_v<empty_with_dtor>);
static_assert(!std::is_trivially_destructible_v<empty_with_dtor>);

struct alignas(64) aligned_component
{
    int value;
    std::array<int, 15> padding;
};

struct reentrant_singleton
{
    reentrant_singleton(nori::ecs::world& owner_world, int value_in, int& observed_in) :
        owner{&owner_world},
        value{value_in},
        observed_in_dtor{&observed_in}
    {
    }

    ~reentrant_singleton()
    {
        if (const reentrant_singleton* const current{owner->find_singleton<reentrant_singleton>()})
        {
            *observed_in_dtor = current->value;
        }
    }

    reentrant_singleton(const reentrant_singleton&) = delete;
    reentrant_singleton(reentrant_singleton&&) = delete;
    reentrant_singleton& operator=(const reentrant_singleton&) = delete;
    reentrant_singleton& operator=(reentrant_singleton&&) = delete;

    nori::ecs::world* owner;
    int value;
    int* observed_in_dtor;
};

static_assert(std::is_aggregate_v<nori::ecs::entity>);
static_assert(std::is_trivially_copyable_v<nori::ecs::entity>);
static_assert(!std::is_copy_constructible_v<nori::ecs::world>);
static_assert(!std::is_move_constructible_v<nori::ecs::world>);

TEST(world_test, adds_finds_and_removes_a_singleton)
{
    nori::ecs::world world;
    const nori::ecs::world& view{world};
    static_assert(std::same_as<decltype(world.find_singleton<position>()), position*>);
    static_assert(std::same_as<decltype(view.find_singleton<position>()), const position*>);

    EXPECT_EQ(world.find_singleton<position>(), nullptr);
    EXPECT_FALSE(world.remove_singleton<position>());

    position* const location{world.add_singleton<position>(1)};
    ASSERT_NE(location, nullptr);
    EXPECT_EQ(world.add_singleton<position>(9), nullptr);
    EXPECT_EQ(view.find_singleton<position>(), location);
    EXPECT_EQ(location->x, 1);

    ASSERT_NE(world.add_singleton<velocity>(2), nullptr);
    EXPECT_EQ(world.find_singleton<position>(), location);
    EXPECT_TRUE(world.remove_singleton<velocity>());
    EXPECT_EQ(world.find_singleton<position>(), location);

    EXPECT_TRUE(world.remove_singleton<position>());
    EXPECT_FALSE(world.remove_singleton<position>());
    EXPECT_EQ(view.find_singleton<position>(), nullptr);
    const position* const replacement{world.add_singleton<position>(3)};
    ASSERT_NE(replacement, nullptr);
    EXPECT_EQ(replacement->x, 3);
}

TEST(world_test, keeps_singletons_independent_across_worlds)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    ASSERT_NE(first_world.add_singleton<position>(1), nullptr);
    EXPECT_EQ(second_world.find_singleton<position>(), nullptr);

    const position* const second_location{second_world.add_singleton<position>(2)};
    ASSERT_NE(second_location, nullptr);
    EXPECT_TRUE(first_world.remove_singleton<position>());
    EXPECT_EQ(second_world.find_singleton<position>(), second_location);
    EXPECT_EQ(second_location->x, 2);
}

TEST(world_test, keeps_singletons_independent_of_entity_components)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 1), nullptr);
    position* const singleton_location{world.add_singleton<position>(2)};
    ASSERT_NE(singleton_location, nullptr);

    int visits{};
    world.each<const position>([&](nori::ecs::entity handle, const position& location)
    {
        ++visits;
        EXPECT_EQ(handle, object);
        EXPECT_EQ(location.x, 1);
    });
    EXPECT_EQ(visits, 1);

    EXPECT_TRUE(world.destroy(object));
    ASSERT_EQ(world.find_singleton<position>(), singleton_location);
    EXPECT_EQ(singleton_location->x, 2);
}

TEST(world_test, duplicate_singleton_addition_preserves_move_only_arguments)
{
    int destructions{};
    nori::ecs::world world;
    ASSERT_NE(world.add_singleton<ownership>(std::make_unique<tracked_resource>(destructions)), nullptr);
    auto resource{std::make_unique<tracked_resource>(destructions)};

    EXPECT_EQ(world.add_singleton<ownership>(std::move(resource)), nullptr);
    EXPECT_NE(resource, nullptr);
    EXPECT_EQ(destructions, 0);
}

TEST(world_test, removing_a_singleton_destroys_its_move_only_value)
{
    int destructions{};
    nori::ecs::world world;
    ASSERT_NE(world.add_singleton<ownership>(std::make_unique<tracked_resource>(destructions)), nullptr);

    EXPECT_TRUE(world.remove_singleton<ownership>());
    EXPECT_EQ(destructions, 1);
}

TEST(world_test, destroying_a_world_destroys_its_move_only_singletons)
{
    int destructions{};
    auto resource{std::make_unique<tracked_resource>(destructions)};
    {
        nori::ecs::world world;
        ASSERT_NE(world.add_singleton<ownership>(std::move(resource)), nullptr);
        EXPECT_EQ(resource, nullptr);
        EXPECT_EQ(destructions, 0);
    }
    EXPECT_EQ(destructions, 1);
}

TEST(world_test, rejects_invalid_and_recycled_entity_handles)
{
    nori::ecs::world world;
    const nori::ecs::entity invalid{};
    const nori::ecs::entity original{world.create()};
    const nori::ecs::entity out_of_range{.index = original.index + 1, .generation = original.generation};

    EXPECT_FALSE(world.is_valid(invalid));
    EXPECT_FALSE(world.is_valid(out_of_range));
    EXPECT_FALSE(world.destroy(invalid));
    EXPECT_TRUE(world.is_valid(original));
    ASSERT_NE(world.add<position>(original, 5), nullptr);
    EXPECT_TRUE(world.destroy(original));
    EXPECT_FALSE(world.destroy(original));

    const nori::ecs::entity replacement{world.create()};
    EXPECT_EQ(replacement.index, original.index);
    EXPECT_NE(replacement.generation, original.generation);
    EXPECT_TRUE(world.is_valid(replacement));
    EXPECT_FALSE(world.is_valid(original));
    EXPECT_EQ(world.find<position>(replacement), nullptr);
    EXPECT_EQ(world.find<position>(original), nullptr);
    EXPECT_EQ(world.add<position>(original, 9), nullptr);
    EXPECT_FALSE(world.remove<position>(original));
}

TEST(world_test, keeps_equal_handles_independent_in_their_issuing_worlds)
{
    nori::ecs::world first_world;
    nori::ecs::world second_world;
    const nori::ecs::entity first{first_world.create()};
    const nori::ecs::entity second{second_world.create()};
    ASSERT_EQ(first, second);

    ASSERT_NE(first_world.add<position>(first, 1), nullptr);
    ASSERT_NE(second_world.add<position>(second, 2), nullptr);

    EXPECT_TRUE(first_world.destroy(first));
    EXPECT_FALSE(first_world.is_valid(first));
    EXPECT_TRUE(second_world.is_valid(second));
    const position* const location{second_world.find<position>(second)};
    ASSERT_NE(location, nullptr);
    EXPECT_EQ(location->x, 2);
}

TEST(world_test, duplicate_add_preserves_the_existing_component)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    position* const location{world.add<position>(object, 1)};
    ASSERT_NE(location, nullptr);
    EXPECT_EQ(world.add<position>(object, 9), nullptr);
    EXPECT_EQ(world.find<position>(object), location);
    EXPECT_EQ(location->x, 1);
}

TEST(world_test, remove_affects_only_the_requested_component_type)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 1), nullptr);
    ASSERT_NE(world.add<velocity>(object, 3), nullptr);
    EXPECT_TRUE(world.remove<position>(object));
    EXPECT_FALSE(world.remove<position>(object));
    EXPECT_EQ(world.find<position>(object), nullptr);
    EXPECT_TRUE(world.is_valid(object));
    const velocity* const motion{world.find<velocity>(object)};
    ASSERT_NE(motion, nullptr);
    EXPECT_EQ(motion->x, 3);
}

TEST(world_test, add_can_restore_a_removed_component_type)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 1), nullptr);
    ASSERT_TRUE(world.remove<position>(object));
    const position* const replacement{world.add<position>(object, 4)};
    ASSERT_NE(replacement, nullptr);
    EXPECT_EQ(replacement->x, 4);
}

TEST(world_test, repairs_sparse_indices_and_preserves_move_only_resources_when_removing)
{
    int destructions{};
    {
        nori::ecs::world world;
        const nori::ecs::entity first{world.create()};
        const nori::ecs::entity middle{world.create()};
        const nori::ecs::entity last{world.create()};
        ASSERT_NE(world.add<position>(first, 5), nullptr);
        ASSERT_NE(world.add<position>(middle, 10), nullptr);
        ASSERT_NE(world.add<position>(last, 20), nullptr);
        ASSERT_NE(world.add<ownership>(first, std::make_unique<tracked_resource>(destructions)), nullptr);
        ASSERT_NE(world.add<ownership>(middle, std::make_unique<tracked_resource>(destructions)), nullptr);
        const ownership* const original{world.add<ownership>(last, std::make_unique<tracked_resource>(destructions))};
        ASSERT_NE(original, nullptr);
        const tracked_resource* const resource{original->resource.get()};

        EXPECT_TRUE(world.destroy(middle));
        EXPECT_EQ(destructions, 1);
        const nori::ecs::entity replacement{world.create()};
        EXPECT_EQ(world.find<position>(replacement), nullptr);
        EXPECT_EQ(world.find<ownership>(replacement), nullptr);

        const ownership* const moved{world.find<ownership>(last)};
        ASSERT_NE(moved, nullptr);
        EXPECT_EQ(moved->resource.get(), resource);
        const position* const location{world.find<position>(last)};
        ASSERT_NE(location, nullptr);
        EXPECT_EQ(location->x, 20);
        EXPECT_TRUE(world.remove<ownership>(last));
        EXPECT_EQ(destructions, 2);
    }
    EXPECT_EQ(destructions, 3);
}

TEST(world_test, visits_only_matching_entities_and_respects_component_constness)
{
    nori::ecs::world world;
    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    const nori::ecs::entity position_only{world.create()};
    const nori::ecs::entity velocity_only{world.create()};
    ASSERT_NE(world.add<position>(first, 10), nullptr);
    ASSERT_NE(world.add<position>(second, 20), nullptr);
    ASSERT_NE(world.add<position>(position_only, 30), nullptr);
    ASSERT_NE(world.add<velocity>(first, 1), nullptr);
    ASSERT_NE(world.add<velocity>(second, 2), nullptr);
    ASSERT_NE(world.add<velocity>(velocity_only, 3), nullptr);
    ASSERT_NE(world.add<position>(world.create(), 40), nullptr);

    std::vector<nori::ecs::entity> visited;
    const auto move = [&visited]<typename Velocity>(nori::ecs::entity handle, position& location, Velocity& motion)
    {
        static_assert(std::same_as<Velocity, const velocity>);
        visited.push_back(handle);
        location.x += motion.x;
    };
    world.each<position, const velocity>(move);
    ASSERT_EQ(visited.size(), 2u);
    EXPECT_NE(visited[0], visited[1]);
    EXPECT_TRUE(visited[0] == first || visited[0] == second);
    EXPECT_TRUE(visited[1] == first || visited[1] == second);

    const nori::ecs::world& view{world};
    static_assert(std::same_as<decltype(view.find<position>(first)), const position*>);
    const position* const first_location{view.find<position>(first)};
    const position* const second_location{view.find<position>(second)};
    const position* const untouched_location{view.find<position>(position_only)};
    ASSERT_NE(first_location, nullptr);
    ASSERT_NE(second_location, nullptr);
    ASSERT_NE(untouched_location, nullptr);
    EXPECT_EQ(first_location->x, 11);
    EXPECT_EQ(second_location->x, 22);
    EXPECT_EQ(untouched_location->x, 30);

    int total{};
    const auto read = [&total]<typename Position, typename Velocity>(nori::ecs::entity, Position& location, Velocity&)
    {
        static_assert(std::same_as<Position, const position>);
        static_assert(std::same_as<Velocity, const velocity>);
        total += location.x;
    };
    view.each<const position, velocity>(read);
    EXPECT_EQ(total, 33);
}

TEST(world_test, skips_queries_with_missing_or_empty_pools)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 1), nullptr);

    int visits{};
    const auto count = [&visits](nori::ecs::entity, const position&, const velocity&)
    {
        ++visits;
    };
    world.each<const position, const velocity>(count);
    ASSERT_NE(world.add<velocity>(object, 2), nullptr);
    ASSERT_TRUE(world.remove<velocity>(object));
    world.each<const position, const velocity>(count);
    EXPECT_EQ(visits, 0);
}

TEST(world_test, appends_components_during_each_without_relocating_existing_components)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 7), nullptr);

    constexpr int additions{512};
    int visits{};
    world.each<position>([&](nori::ecs::entity&& handle, position& location)
    {
        ++visits;
        ASSERT_EQ(handle, object);
        for (int i{}; i < additions; ++i)
        {
            ASSERT_NE(world.add<position>(world.create(), i), nullptr);
        }

        ASSERT_EQ(world.find<position>(object), std::addressof(location));
        EXPECT_EQ(location.x, 7);
        location.x = 9;
    });
    EXPECT_EQ(visits, 1);

    const position* const location{world.find<position>(object)};
    ASSERT_NE(location, nullptr);
    EXPECT_EQ(location->x, 9);
    visits = 0;
    world.each<const position>([&visits](nori::ecs::entity, const position&)
    {
        ++visits;
    });
    EXPECT_EQ(visits, additions + 1);
}

TEST(world_test, matches_components_added_to_pending_entities)
{
    nori::ecs::world world;
    const nori::ecs::entity pending{world.create()};
    const nori::ecs::entity current{world.create()};
    ASSERT_NE(world.add<position>(pending, 0), nullptr);
    ASSERT_NE(world.add<position>(current, 0), nullptr);
    ASSERT_NE(world.add<velocity>(current, 1), nullptr);
    ASSERT_NE(world.add<velocity>(world.create(), 2), nullptr);
    ASSERT_NE(world.add<velocity>(world.create(), 3), nullptr);

    std::vector<nori::ecs::entity> visited;
    world.each<const position, const velocity>([&](nori::ecs::entity handle, const position&, const velocity&)
    {
        visited.push_back(handle);
        if (handle == current)
        {
            EXPECT_NE(world.add<velocity>(pending, 4), nullptr);
        }
    });
    EXPECT_EQ(visited, (std::vector<nori::ecs::entity>{current, pending}));
}

TEST(world_test, removes_the_current_component_and_repairs_indices_across_pages)
{
    constexpr std::size_t component_count{257};
    nori::ecs::world world;
    std::array<nori::ecs::entity, component_count> objects{};
    for (std::size_t i{}; i < objects.size(); ++i)
    {
        objects[i] = world.create();
        ASSERT_NE(world.add<position>(objects[i], static_cast<int>(i)), nullptr);
    }

    const nori::ecs::entity removed{objects[1]};
    std::array<int, component_count> visits{};
    world.each<const position>([&](nori::ecs::entity handle, const position& location)
    {
        const std::size_t index{static_cast<std::size_t>(location.x)};
        ASSERT_LT(index, objects.size());
        EXPECT_EQ(handle, objects[index]);
        ++visits[index];
        if (handle == removed)
        {
            EXPECT_TRUE(world.remove<position>(handle));
        }
    });

    std::array<int, component_count> expected_visits;
    expected_visits.fill(1);
    EXPECT_EQ(visits, expected_visits);
    EXPECT_TRUE(world.is_valid(removed));
    EXPECT_EQ(world.find<position>(removed), nullptr);
    const position* const moved{world.find<position>(objects.back())};
    ASSERT_NE(moved, nullptr);
    EXPECT_EQ(moved->x, static_cast<int>(objects.size() - 1));
}

TEST(world_test, destroys_current_entities_without_skipping_matches)
{
    nori::ecs::world world;
    std::array<nori::ecs::entity, 3> matches{};
    for (nori::ecs::entity& handle : matches)
    {
        handle = world.create();
        ASSERT_NE(world.add<position>(handle, 0), nullptr);
        ASSERT_NE(world.add<velocity>(handle, 1), nullptr);
    }
    const nori::ecs::entity position_only{world.create()};
    ASSERT_NE(world.add<position>(position_only, 2), nullptr);

    std::size_t visits{};
    world.each<position, const velocity>([&](nori::ecs::entity handle, position&, const velocity&)
    {
        ++visits;
        EXPECT_TRUE(world.destroy(handle));
    });
    EXPECT_EQ(visits, matches.size());
    for (const nori::ecs::entity handle : matches)
    {
        EXPECT_FALSE(world.is_valid(handle));
    }
    EXPECT_TRUE(world.is_valid(position_only));
}

TEST(world_test, allows_removal_when_nested_callbacks_share_the_current_entity)
{
    nori::ecs::world world;
    const nori::ecs::entity object{world.create()};
    ASSERT_NE(world.add<position>(object, 1), nullptr);
    ASSERT_NE(world.add<velocity>(object, 2), nullptr);

    const nori::ecs::world& view{world};
    view.each<position>([&](nori::ecs::entity outer, const position&)
    {
        world.each<velocity>([&](nori::ecs::entity inner, velocity&)
        {
            ASSERT_EQ(inner, outer);
            EXPECT_TRUE(world.remove<velocity>(inner));
        });
        EXPECT_EQ(world.find<velocity>(outer), nullptr);
        EXPECT_TRUE(world.destroy(outer));
        EXPECT_FALSE(world.destroy(outer));
        EXPECT_FALSE(world.remove<position>(outer));
    });
    EXPECT_FALSE(world.is_valid(object));
}

TEST(world_test, destroys_the_current_entity_in_a_nested_query_over_a_separate_pool)
{
    nori::ecs::world world;
    ASSERT_NE(world.add<position>(world.create(), 1), nullptr);
    ASSERT_NE(world.add<position>(world.create(), 2), nullptr);
    const nori::ecs::entity moving{world.create()};
    ASSERT_NE(world.add<velocity>(moving, 3), nullptr);

    int visits{};
    int total{};
    world.each<const position>([&](nori::ecs::entity outer, const position& location)
    {
        world.each<const velocity>([&](nori::ecs::entity inner, const velocity&)
        {
            EXPECT_EQ(inner, moving);
            EXPECT_TRUE(world.destroy(inner));
        });
        ASSERT_EQ(world.find<position>(outer), std::addressof(location));
        ++visits;
        total += location.x;
    });
    EXPECT_FALSE(world.is_valid(moving));
    EXPECT_EQ(visits, 2);
    EXPECT_EQ(total, 3);
}

TEST(world_test, manages_non_movable_singletons)
{
    int destructions{};
    {
        nori::ecs::world world;
        non_movable_singleton* const singleton{world.add_singleton<non_movable_singleton>(destructions)};
        ASSERT_NE(singleton, nullptr);
        EXPECT_EQ(world.add_singleton<non_movable_singleton>(destructions), nullptr);
        EXPECT_EQ(world.find_singleton<non_movable_singleton>(), singleton);
        EXPECT_TRUE(world.remove_singleton<non_movable_singleton>());
        EXPECT_EQ(destructions, 1);
        EXPECT_EQ(world.find_singleton<non_movable_singleton>(), nullptr);

        ASSERT_NE(world.add_singleton<non_movable_singleton>(destructions), nullptr);
    }
    EXPECT_EQ(destructions, 2);
}

TEST(world_test, stores_and_queries_empty_tag_components)
{
    nori::ecs::world world;
    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    const nori::ecs::entity untagged{world.create()};

    ASSERT_NE(world.add<position>(first, 10), nullptr);
    ASSERT_NE(world.add<position>(second, 20), nullptr);
    ASSERT_NE(world.add<position>(untagged, 30), nullptr);

    ASSERT_NE(world.add<marker_tag>(first), nullptr);
    ASSERT_NE(world.add<marker_tag>(second), nullptr);
    EXPECT_EQ(world.add<marker_tag>(first), nullptr);
    EXPECT_NE(world.find<marker_tag>(first), nullptr);
    EXPECT_EQ(world.find<marker_tag>(untagged), nullptr);

    int constructed_flag{};
    ASSERT_NE(world.add<tag_with_ctor>(first, constructed_flag), nullptr);
    EXPECT_EQ(constructed_flag, 1);

    int tag_visits{};
    world.each<marker_tag>([&](nori::ecs::entity, marker_tag&)
    {
        ++tag_visits;
    });
    EXPECT_EQ(tag_visits, 2);

    int combined_sum{};
    world.each<position, const marker_tag>([&](nori::ecs::entity, position& location, const marker_tag&)
    {
        combined_sum += location.x;
    });
    EXPECT_EQ(combined_sum, 30);

    EXPECT_TRUE(world.remove<marker_tag>(first));
    EXPECT_FALSE(world.remove<marker_tag>(first));
    EXPECT_EQ(world.find<marker_tag>(first), nullptr);
    EXPECT_NE(world.find<marker_tag>(second), nullptr);
    EXPECT_TRUE(world.destroy(second));
    EXPECT_EQ(world.find<marker_tag>(second), nullptr);
}

TEST(world_test, invokes_destructors_for_non_trivial_empty_components)
{
    empty_with_dtor::destructions = 0;
    {
        nori::ecs::world world;
        const nori::ecs::entity first{world.create()};
        const nori::ecs::entity second{world.create()};
        ASSERT_NE(world.add<empty_with_dtor>(first), nullptr);
        ASSERT_NE(world.add<empty_with_dtor>(second), nullptr);

        EXPECT_TRUE(world.remove<empty_with_dtor>(first));
        EXPECT_EQ(empty_with_dtor::destructions, 1);
    }
    EXPECT_EQ(empty_with_dtor::destructions, 2);
}

TEST(world_test, handles_sparse_pages_across_large_entity_indices)
{
    nori::ecs::world world;
    std::vector<nori::ecs::entity> entities;
    entities.reserve(5000);
    for (int i{}; i < 5000; ++i)
    {
        entities.push_back(world.create());
    }

    const nori::ecs::entity first{entities.front()};
    const nori::ecs::entity middle{entities[2500]};
    const nori::ecs::entity last{entities.back()};

    ASSERT_NE(world.add<position>(first, 1), nullptr);
    ASSERT_NE(world.add<position>(last, 2), nullptr);

    EXPECT_EQ(world.find<position>(middle), nullptr);
    ASSERT_NE(world.find<position>(first), nullptr);
    ASSERT_NE(world.find<position>(last), nullptr);
    EXPECT_EQ(world.find<position>(last)->x, 2);

    int total{};
    world.each<const position>([&](nori::ecs::entity, const position& location)
    {
        total += location.x;
    });
    EXPECT_EQ(total, 3);

    EXPECT_TRUE(world.remove<position>(first));
    EXPECT_EQ(world.find<position>(first), nullptr);
    EXPECT_TRUE(world.destroy(last));
    EXPECT_EQ(world.find<position>(last), nullptr);
}

TEST(world_test, preserves_alignment_for_over_aligned_components)
{
    nori::ecs::world world;
    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    const nori::ecs::entity third{world.create()};

    aligned_component* const first_ptr{world.add<aligned_component>(first, 1)};
    aligned_component* const second_ptr{world.add<aligned_component>(second, 2)};
    aligned_component* const third_ptr{world.add<aligned_component>(third, 3)};
    ASSERT_NE(first_ptr, nullptr);
    ASSERT_NE(second_ptr, nullptr);
    ASSERT_NE(third_ptr, nullptr);

    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(first_ptr) % 64, 0u);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(second_ptr) % 64, 0u);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(third_ptr) % 64, 0u);

    EXPECT_TRUE(world.remove<aligned_component>(first));
    const aligned_component* const moved_third{world.find<aligned_component>(third)};
    ASSERT_NE(moved_third, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(moved_third) % 64, 0u);
    EXPECT_EQ(moved_third->value, 3);
}

TEST(world_test, safely_handles_removing_multiple_entities_during_each)
{
    nori::ecs::world world;
    std::array<nori::ecs::entity, 4> entities{};
    for (std::size_t i{}; i < entities.size(); ++i)
    {
        entities[i] = world.create();
        ASSERT_NE(world.add<position>(entities[i], static_cast<int>(i)), nullptr);
    }

    int visits{};
    world.each<position>([&](nori::ecs::entity handle, position&)
    {
        ++visits;
        EXPECT_TRUE(world.destroy(handle));
        if (world.is_valid(entities[0]) && handle != entities[0])
        {
            EXPECT_TRUE(world.destroy(entities[0]));
        }
    });

    EXPECT_GT(visits, 0);
    EXPECT_FALSE(world.is_valid(entities[0]));
    EXPECT_FALSE(world.is_valid(entities[3]));
}

TEST(world_test, tracks_entity_count_across_create_destroy_and_reuse)
{
    nori::ecs::world world;
    EXPECT_EQ(world.entity_count(), 0u);

    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    EXPECT_EQ(world.entity_count(), 2u);

    EXPECT_FALSE(world.destroy(nori::ecs::entity{}));
    EXPECT_EQ(world.entity_count(), 2u);

    EXPECT_TRUE(world.destroy(first));
    EXPECT_EQ(world.entity_count(), 1u);
    EXPECT_FALSE(world.destroy(first));
    EXPECT_EQ(world.entity_count(), 1u);

    const nori::ecs::entity recycled{world.create()};
    EXPECT_EQ(recycled.index, first.index);
    EXPECT_EQ(world.entity_count(), 2u);

    EXPECT_TRUE(world.destroy(second));
    EXPECT_TRUE(world.destroy(recycled));
    EXPECT_EQ(world.entity_count(), 0u);
}

TEST(world_test, clears_entities_and_components_without_colliding_handles_or_clearing_singletons)
{
    nori::ecs::world world;
    world.clear();
    EXPECT_EQ(world.entity_count(), 0u);

    world.set_time_scale(0.5f);
    ASSERT_NE(world.add_singleton<position>(99), nullptr);

    int destructions{};
    empty_with_dtor::destructions = 0;

    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    const nori::ecs::entity destroyed_before_clear{world.create()};
    ASSERT_TRUE(world.destroy(destroyed_before_clear));

    ASSERT_NE(world.add<ownership>(first, std::make_unique<tracked_resource>(destructions)), nullptr);
    ASSERT_NE(world.add<marker_tag>(first), nullptr);
    ASSERT_NE(world.add<empty_with_dtor>(second), nullptr);
    EXPECT_EQ(world.entity_count(), 2u);

    world.clear();
    EXPECT_EQ(world.entity_count(), 0u);
    EXPECT_FALSE(world.is_valid(first));
    EXPECT_FALSE(world.is_valid(second));
    EXPECT_EQ(destructions, 1);
    EXPECT_EQ(empty_with_dtor::destructions, 1);
    EXPECT_TRUE(world.has_singleton<position>());
    EXPECT_EQ(world.find_singleton<position>()->x, 99);
    EXPECT_FLOAT_EQ(world.time_scale(), 0.5f);

    const nori::ecs::entity reused_a{world.create()};
    const nori::ecs::entity reused_b{world.create()};
    EXPECT_NE(reused_a, first);
    EXPECT_NE(reused_a, second);
    EXPECT_NE(reused_b, first);
    EXPECT_NE(reused_b, second);
    EXPECT_FALSE(world.is_valid(first));
    EXPECT_FALSE(world.is_valid(second));
    EXPECT_EQ(world.entity_count(), 2u);

    ASSERT_NE(world.add<position>(reused_a, 7), nullptr);
    world.each<position>([&](nori::ecs::entity, position&)
    {
        world.clear();
    });
    EXPECT_EQ(world.entity_count(), 0u);
    EXPECT_FALSE(world.is_valid(reused_a));
    EXPECT_FALSE(world.is_valid(reused_b));
}

TEST(world_test, sets_and_checks_singletons)
{
    nori::ecs::world world;
    const nori::ecs::world& view{world};
    EXPECT_FALSE(view.has_singleton<non_movable_singleton>());
    EXPECT_FALSE(view.has_singleton<reentrant_singleton>());

    int destructions{};
    non_movable_singleton* const initial{world.set_singleton<non_movable_singleton>(destructions)};
    ASSERT_NE(initial, nullptr);
    EXPECT_TRUE(view.has_singleton<non_movable_singleton>());
    EXPECT_EQ(world.find_singleton<non_movable_singleton>(), initial);

    non_movable_singleton* const replaced{world.set_singleton<non_movable_singleton>(destructions)};
    ASSERT_NE(replaced, nullptr);
    EXPECT_EQ(destructions, 1);
    EXPECT_TRUE(view.has_singleton<non_movable_singleton>());
    EXPECT_EQ(world.find_singleton<non_movable_singleton>(), replaced);

    int observed_during_replace{-1};
    ASSERT_NE(world.set_singleton<reentrant_singleton>(world, 10, observed_during_replace), nullptr);
    ASSERT_NE(world.set_singleton<reentrant_singleton>(world, 42, observed_during_replace), nullptr);
    EXPECT_EQ(observed_during_replace, 42);
    EXPECT_TRUE(world.remove_singleton<reentrant_singleton>());
    EXPECT_FALSE(view.has_singleton<reentrant_singleton>());
}

TEST(world_test, sets_components_for_insert_replace_tags_and_move_only_types)
{
    nori::ecs::world world;
    EXPECT_EQ(world.set<position>(nori::ecs::entity{}, 1), nullptr);

    const nori::ecs::entity handle{world.create()};
    position* const inserted{world.set<position>(handle, 5)};
    ASSERT_NE(inserted, nullptr);
    EXPECT_EQ(inserted->x, 5);

    position* const updated{world.set<position>(handle, world.find<position>(handle)->x + 10)};
    EXPECT_EQ(updated, inserted);
    EXPECT_EQ(updated->x, 15);

    position* const value_initialized{world.set<position>(handle)};
    EXPECT_EQ(value_initialized, inserted);
    EXPECT_EQ(value_initialized->x, 0);

    int destructions{};
    ownership* const owned{world.set<ownership>(handle, std::make_unique<tracked_resource>(destructions))};
    ASSERT_NE(owned, nullptr);
    EXPECT_EQ(destructions, 0);

    ownership* const replaced_owned{world.set<ownership>(handle, std::make_unique<tracked_resource>(destructions))};
    EXPECT_EQ(replaced_owned, owned);
    EXPECT_EQ(destructions, 1);

    marker_tag* const tag_a{world.set<marker_tag>(handle)};
    marker_tag* const tag_b{world.set<marker_tag>(handle)};
    ASSERT_NE(tag_a, nullptr);
    EXPECT_EQ(tag_b, tag_a);

    int flag_a{};
    int flag_b{};
    ASSERT_NE(world.set<tag_with_ctor>(handle, flag_a), nullptr);
    ASSERT_NE(world.set<tag_with_ctor>(handle, flag_b), nullptr);
    EXPECT_EQ(flag_a, 1);
    EXPECT_EQ(flag_b, 1);

    empty_with_dtor::destructions = 0;
    ASSERT_NE(world.set<empty_with_dtor>(handle), nullptr);
    ASSERT_NE(world.set<empty_with_dtor>(handle), nullptr);
    EXPECT_EQ(empty_with_dtor::destructions, 1);

    ASSERT_TRUE(world.destroy(handle));
    EXPECT_EQ(destructions, 2);
    EXPECT_EQ(empty_with_dtor::destructions, 2);
    EXPECT_EQ(world.set<position>(handle, 99), nullptr);
}

TEST(world_test, checks_single_and_multiple_components_with_has)
{
    nori::ecs::world world;
    const nori::ecs::world& view{world};
    EXPECT_FALSE(view.has<position>(nori::ecs::entity{}));
    EXPECT_FALSE((view.has<position, velocity>(nori::ecs::entity{})));

    const nori::ecs::entity handle{world.create()};
    EXPECT_FALSE(view.has<position>(handle));
    EXPECT_FALSE((view.has<position, velocity>(handle)));

    ASSERT_NE(world.add<position>(handle, 1), nullptr);
    ASSERT_NE(world.add<marker_tag>(handle), nullptr);
    EXPECT_TRUE(world.has<position>(handle));
    EXPECT_TRUE(view.has<marker_tag>(handle));
    EXPECT_TRUE((view.has<position, marker_tag>(handle)));
    EXPECT_FALSE((view.has<position, velocity>(handle)));

    ASSERT_NE(world.add<velocity>(handle, 2), nullptr);
    EXPECT_TRUE((view.has<position, velocity, marker_tag>(handle)));

    EXPECT_TRUE(world.remove<velocity>(handle));
    EXPECT_FALSE(view.has<velocity>(handle));
    EXPECT_FALSE((view.has<position, velocity>(handle)));
    EXPECT_TRUE(view.has<position>(handle));

    world.clear();
    EXPECT_FALSE(view.has<position>(handle));
}

TEST(world_test, view_filters_with_and_without_components)
{
    nori::ecs::world world;
    const nori::ecs::world& const_world{world};
    const auto empty_view{world.view<position, const velocity>().without<marker_tag>()};

    const nori::ecs::entity moving{world.create()};
    const nori::ecs::entity frozen_entity{world.create()};
    const nori::ecs::entity hidden_entity{world.create()};
    const nori::ecs::entity tag_only{world.create()};

    ASSERT_NE(world.add<position>(moving, 10), nullptr);
    ASSERT_NE(world.add<velocity>(moving, 2), nullptr);
    ASSERT_NE(world.add<position>(frozen_entity, 20), nullptr);
    ASSERT_NE(world.add<velocity>(frozen_entity, 3), nullptr);
    ASSERT_NE(world.add<marker_tag>(frozen_entity), nullptr);
    ASSERT_NE(world.add<position>(hidden_entity, 30), nullptr);
    ASSERT_NE(world.add<velocity>(hidden_entity, 4), nullptr);
    ASSERT_NE(world.add<tag_with_ctor>(hidden_entity), nullptr);
    ASSERT_NE(world.add<marker_tag>(tag_only), nullptr);

    std::vector<int> visited;
    empty_view.each([&](nori::ecs::entity, position& pos, const velocity& vel)
    {
        pos.x += vel.x;
        visited.push_back(pos.x);
    });
    ASSERT_EQ(visited.size(), 2u);
    EXPECT_EQ(world.find<position>(moving)->x, 12);
    EXPECT_EQ(world.find<position>(frozen_entity)->x, 20);
    EXPECT_EQ(world.find<position>(hidden_entity)->x, 34);

    int chained_sum{};
    const_world.view<position, velocity>()
        .without<marker_tag>()
        .without<tag_with_ctor>()
        .each([&](nori::ecs::entity, const position& pos, const velocity& vel)
    {
        chained_sum += pos.x + vel.x;
    });
    EXPECT_EQ(chained_sum, 14);

    int variadic_without_sum{};
    world.view<const position>().without<marker_tag, tag_with_ctor>().each([&](nori::ecs::entity, const position& pos)
    {
        variadic_without_sum += pos.x;
    });
    EXPECT_EQ(variadic_without_sum, 12);

    int with_sum{};
    world.view<const position>().with<marker_tag>().without<tag_with_ctor>().each([&](nori::ecs::entity, const position& pos)
    {
        with_sum += pos.x;
    });
    EXPECT_EQ(with_sum, 20);

    int missing_exclude_count{};
    world.view<const position>().without<aligned_component>().each([&](nori::ecs::entity, const position&)
    {
        ++missing_exclude_count;
    });
    EXPECT_EQ(missing_exclude_count, 3);

    int missing_with_count{};
    world.view<const position>().with<aligned_component>().each([&](nori::ecs::entity, const position&)
    {
        ++missing_with_count;
    });
    EXPECT_EQ(missing_with_count, 0);

    int conflicting_count{};
    world.view<position>().without<position>().each([&](nori::ecs::entity, position&)
    {
        ++conflicting_count;
    });
    world.view<position>().with<marker_tag>().without<marker_tag>().each([&](nori::ecs::entity, position&)
    {
        ++conflicting_count;
    });
    EXPECT_EQ(conflicting_count, 0);
}

TEST(world_test, view_and_each_support_entity_less_callbacks)
{
    nori::ecs::world world;
    const nori::ecs::world& const_world{world};

    const nori::ecs::entity first{world.create()};
    const nori::ecs::entity second{world.create()};
    ASSERT_NE(world.add<position>(first, 3), nullptr);
    ASSERT_NE(world.add<velocity>(first, 4), nullptr);
    ASSERT_NE(world.add<position>(second, 5), nullptr);
    ASSERT_NE(world.add<velocity>(second, 6), nullptr);
    ASSERT_NE(world.add<marker_tag>(second), nullptr);

    world.each<position, const velocity>([](position& pos, const velocity& vel)
    {
        pos.x += vel.x;
    });
    EXPECT_EQ(world.find<position>(first)->x, 7);
    EXPECT_EQ(world.find<position>(second)->x, 11);

    world.view<position>().without<marker_tag>().each([](position& pos)
    {
        pos.x *= 2;
    });
    EXPECT_EQ(world.find<position>(first)->x, 14);
    EXPECT_EQ(world.find<position>(second)->x, 11);

    int total{};
    const_world.each<position>([&](const position& pos)
    {
        total += pos.x;
    });
    EXPECT_EQ(total, 25);
}

template <typename View>
concept beginnable_view = requires(const View& target) { target.begin(); };

template <typename View>
concept entity_each_view = requires(const View& target) { target.each([](nori::ecs::entity)
                                                          {
                                                          }); };

TEST(world_test, view_supports_entity_only_iteration_with_empty_include_list)
{
    nori::ecs::world world;
    using empty_view_t = decltype(world.view<>());
    static_assert(!beginnable_view<empty_view_t>);
    static_assert(!entity_each_view<empty_view_t>);

    const nori::ecs::entity included{world.create()};
    const nori::ecs::entity excluded{world.create()};
    const nori::ecs::entity untagged{world.create()};
    ASSERT_NE(world.add<marker_tag>(included), nullptr);
    ASSERT_NE(world.add<marker_tag>(excluded), nullptr);
    ASSERT_NE(world.add<velocity>(excluded, 1), nullptr);
    ASSERT_NE(world.add<position>(untagged, 9), nullptr);

    std::vector<nori::ecs::entity> each_entities;
    world.view<>().with<marker_tag>().without<velocity>().each([&](nori::ecs::entity handle)
    {
        each_entities.push_back(handle);
    });
    ASSERT_EQ(each_entities.size(), 1u);
    EXPECT_EQ(each_entities[0], included);

    std::vector<nori::ecs::entity> range_entities;
    for (const nori::ecs::entity handle : world.view<>().with<marker_tag>().without<velocity>())
    {
        range_entities.push_back(handle);
    }
    ASSERT_EQ(range_entities.size(), 1u);
    EXPECT_EQ(range_entities[0], included);
}

TEST(world_test, view_supports_range_based_for_early_exit_and_safe_removal)
{
    nori::ecs::world world;
    const nori::ecs::world& const_world{world};

    using mutable_view_t = decltype(world.view<position, const velocity>().without<marker_tag>());
    using const_view_t = decltype(const_world.view<position, velocity>().without<marker_tag>());
    using entity_view_t = decltype(world.view<>().with<marker_tag>());
    static_assert(std::ranges::input_range<mutable_view_t>);
    static_assert(std::ranges::input_range<const_view_t>);
    static_assert(std::ranges::input_range<entity_view_t>);
    static_assert(std::same_as<std::ranges::range_reference_t<mutable_view_t>, std::tuple<nori::ecs::entity, position&, const velocity&>>);
    static_assert(std::same_as<std::ranges::range_reference_t<const_view_t>, std::tuple<nori::ecs::entity, const position&, const velocity&>>);

    const nori::ecs::entity a{world.create()};
    const nori::ecs::entity b{world.create()};
    const nori::ecs::entity c{world.create()};
    ASSERT_NE(world.add<position>(a, 1), nullptr);
    ASSERT_NE(world.add<velocity>(a, 10), nullptr);
    ASSERT_NE(world.add<position>(b, 2), nullptr);
    ASSERT_NE(world.add<velocity>(b, 20), nullptr);
    ASSERT_NE(world.add<marker_tag>(b), nullptr);
    ASSERT_NE(world.add<position>(c, 3), nullptr);
    ASSERT_NE(world.add<velocity>(c, 30), nullptr);

    for (auto [handle, pos, vel] : world.view<position, const velocity>().without<marker_tag>())
    {
        EXPECT_TRUE(world.is_valid(handle));
        pos.x += vel.x;
    }
    EXPECT_EQ(world.find<position>(a)->x, 11);
    EXPECT_EQ(world.find<position>(b)->x, 2);
    EXPECT_EQ(world.find<position>(c)->x, 33);

    int early_exit_visits{};
    for (auto [handle, pos, vel] : const_world.view<position, velocity>().without<marker_tag>())
    {
        ++early_exit_visits;
        EXPECT_EQ(pos.x, 33);
        EXPECT_EQ(vel.x, 30);
        break;
    }
    EXPECT_EQ(early_exit_visits, 1);

    int destroy_visits{};
    for (auto [handle, pos] : world.view<position>().without<marker_tag>())
    {
        ++destroy_visits;
        EXPECT_TRUE(world.destroy(handle));
    }
    EXPECT_EQ(destroy_visits, 2);
    EXPECT_FALSE(world.is_valid(a));
    EXPECT_TRUE(world.is_valid(b));
    EXPECT_FALSE(world.is_valid(c));

    int clear_visits{};
    for ([[maybe_unused]] const auto& _ : world.view<position>())
    {
        ++clear_visits;
        world.clear();
    }
    EXPECT_EQ(clear_visits, 1);
    EXPECT_EQ(world.entity_count(), 0u);
}
} // namespace
