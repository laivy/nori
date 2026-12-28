#include <cstdint>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/handle.hpp>

#include "core_test_helpers.hpp"

namespace
{
using test_unique_handle = nori::core::unique_handle<test_handle, potentially_throwing_move_deleter>;

static_assert(std::is_move_assignable_v<test_unique_handle>);
static_assert(std::is_move_constructible_v<test_unique_handle>);

TEST(handle_test, handle_validity_depends_on_the_index)
{
    const test_handle empty{};
    const test_handle zero_generation{1, 0};
    EXPECT_FALSE(empty);
    EXPECT_TRUE(zero_generation);
    EXPECT_TRUE((test_handle{1, 2}));
}

TEST(handle_test, handle_equality_depends_on_index_and_generation)
{
    const test_handle first{1, 2};
    const test_handle same{1, 2};
    const test_handle other_generation{1, 3};
    const test_handle other_index{2, 2};
    EXPECT_EQ(first, same);
    EXPECT_NE(first, other_generation);
    EXPECT_NE(first, other_index);
}

TEST(handle_test, unordered_set_deduplicates_equal_handles)
{
    const std::unordered_set<test_handle> handles{{1, 2}, {1, 2}, {1, 3}, {2, 2}};
    EXPECT_EQ(handles.size(), 3u);
}

TEST(handle_test, unique_handle_default_is_empty)
{
    const test_unique_handle owner;
    EXPECT_FALSE(owner);
    EXPECT_EQ(owner.get(), test_handle{});
}

TEST(handle_test, unique_handle_move_construction_transfers_ownership)
{
    std::vector<test_handle> destroyed;
    const test_handle first{1, 1};
    {
        nori::core::unique_handle owner{first, handle_deleter{&destroyed}};
        const nori::core::unique_handle<test_handle, handle_deleter> moved{std::move(owner)};
        EXPECT_FALSE(owner);
        EXPECT_EQ(moved.get(), first);
        EXPECT_TRUE(destroyed.empty());
    }
    EXPECT_EQ(destroyed, (std::vector{first}));
}

TEST(handle_test, unique_handle_reset_replaces_and_destroys_the_previous_handle)
{
    std::vector<test_handle> destroyed;
    const test_handle first{1, 1};
    const test_handle second{2, 1};
    {
        nori::core::unique_handle owner{first, handle_deleter{&destroyed}};
        owner.reset(second);
        EXPECT_EQ(destroyed, (std::vector{first}));
        EXPECT_EQ(owner.get(), second);
    }
    EXPECT_EQ(destroyed, (std::vector{first, second}));
}

TEST(handle_test, unique_handle_release_returns_the_handle_without_destroying_it)
{
    std::vector<test_handle> destroyed;
    const test_handle handle{1, 1};
    {
        nori::core::unique_handle owner{handle, handle_deleter{&destroyed}};
        EXPECT_EQ(owner.release(), handle);
        EXPECT_FALSE(owner);
    }
    EXPECT_TRUE(destroyed.empty());
}

TEST(handle_test, unique_handle_can_take_ownership_after_release)
{
    std::vector<test_handle> destroyed;
    const test_handle first{1, 1};
    const test_handle second{2, 1};
    {
        nori::core::unique_handle owner{first, handle_deleter{&destroyed}};
        ASSERT_EQ(owner.release(), first);
        owner.reset(second);
        EXPECT_EQ(owner.get(), second);
    }
    EXPECT_EQ(destroyed, (std::vector{second}));
}

TEST(handle_test, unique_handle_move_assignment_releases_previous_handle)
{
    std::vector<test_handle> first_destroyed;
    std::vector<test_handle> second_destroyed;
    const test_handle first{1, 1};
    const test_handle second{2, 1};
    {
        nori::core::unique_handle owner{first, handle_deleter{&first_destroyed}};
        nori::core::unique_handle other{second, handle_deleter{&second_destroyed}};
        owner = std::move(other);
        EXPECT_FALSE(other);
        EXPECT_EQ(first_destroyed, (std::vector<test_handle>{first}));
        EXPECT_EQ(owner.get(), second);
    }
    EXPECT_EQ(second_destroyed, (std::vector<test_handle>{second}));
}

TEST(handle_test, unique_handle_self_move_assignment_preserves_the_owned_handle)
{
    std::vector<test_handle> destroyed;
    const test_handle first{1, 1};
    {
        nori::core::unique_handle owner{first, handle_deleter{&destroyed}};
        nori::core::unique_handle<test_handle, handle_deleter>& alias{owner};
        owner = std::move(alias);
        EXPECT_TRUE(owner);
        EXPECT_EQ(owner.get(), first);
        EXPECT_TRUE(destroyed.empty());
    }
    EXPECT_EQ(destroyed, (std::vector<test_handle>{first}));
}
} // namespace
