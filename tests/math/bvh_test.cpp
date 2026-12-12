#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/math.hpp>

#include "math_test_helpers.hpp"

namespace
{
TEST(bvh_test, bvh2_lifecycle_crud_and_validation)
{
    nori::math::bvh2<int> tree{0.5f};
    EXPECT_TRUE(tree.empty());
    EXPECT_EQ(tree.size(), 0u);

    // Invalid bounds rejected
    const auto bad_handle{tree.insert(1, nori::math::aabb2{{5.0f, 0.0f}, {1.0f, 2.0f}})};
    EXPECT_FALSE(bad_handle);
    EXPECT_TRUE(tree.empty());

    const auto h1{tree.insert(10, nori::math::aabb2{{0.0f, 0.0f}, {2.0f, 2.0f}})};
    const auto h2{tree.insert(20, nori::math::aabb2{{10.0f, 10.0f}, {12.0f, 12.0f}})};
    EXPECT_TRUE(h1);
    EXPECT_TRUE(h2);
    EXPECT_EQ(tree.size(), 2u);
    EXPECT_TRUE(tree.contains(h1));
    ASSERT_NE(tree.find(h1), nullptr);
    EXPECT_EQ(*tree.find(h1), 10);
    EXPECT_EQ(tree.bounds(h1), (nori::math::aabb2{{0.0f, 0.0f}, {2.0f, 2.0f}}));

    // Small update stays within fat bounds; invalid update fails
    EXPECT_FALSE(tree.update(h1, nori::math::aabb2{{2.0f, 0.0f}, {1.0f, 2.0f}}));
    EXPECT_TRUE(tree.update(h1, nori::math::aabb2{{0.1f, 0.1f}, {2.1f, 2.1f}}));
    EXPECT_EQ(tree.bounds(h1), (nori::math::aabb2{{0.1f, 0.1f}, {2.1f, 2.1f}}));

    // Large move re-inserts into new tree location
    EXPECT_TRUE(tree.update(h1, nori::math::aabb2{{50.0f, 50.0f}, {52.0f, 52.0f}}));
    std::vector<int> hits;
    tree.query(nori::math::aabb2{{-1.0f, -1.0f}, {3.0f, 3.0f}}, [&](int value)
    {
        hits.push_back(value);
    });
    EXPECT_TRUE(hits.empty());

    tree.query(nori::math::aabb2{{49.0f, 49.0f}, {53.0f, 53.0f}}, [&](int value)
    {
        hits.push_back(value);
    });
    ASSERT_EQ(hits.size(), 1u);
    EXPECT_EQ(hits[0], 10);

    // Remove and stale handle rejection
    EXPECT_TRUE(tree.remove(h1));
    EXPECT_FALSE(tree.remove(h1));
    EXPECT_FALSE(tree.contains(h1));
    EXPECT_EQ(tree.find(h1), nullptr);
    EXPECT_FALSE(tree.bounds(h1).has_value());
    EXPECT_FALSE(tree.update(h1, nori::math::aabb2{{0.0f, 0.0f}, {1.0f, 1.0f}}));
    EXPECT_EQ(tree.size(), 1u);

    tree.clear();
    EXPECT_TRUE(tree.empty());
    EXPECT_EQ(tree.size(), 0u);
    EXPECT_FALSE(tree.contains(h2));
}

TEST(bvh_test, bvh2_query_and_raycast_match_brute_force_over_updates_and_removals)
{
    struct item_record
    {
        nori::math::bvh2<int>::handle handle;
        nori::math::aabb2 bounds;
        int id;
        bool alive;
    };

    nori::math::bvh2<int> tree{0.25f};
    std::vector<item_record> records;
    std::mt19937 rng{1337u};
    std::uniform_real_distribution<float> pos_dist{-200.0f, 200.0f};
    std::uniform_real_distribution<float> size_dist{0.5f, 30.0f};

    for (int i{0}; i < 240; ++i)
    {
        const float x{pos_dist(rng)};
        const float y{pos_dist(rng)};
        const nori::math::aabb2 box{{x, y}, {x + size_dist(rng), y + size_dist(rng)}};
        records.push_back({tree.insert(i, box), box, i, true});
    }

    // Update some boxes (both small and huge jumps) and remove some boxes
    for (std::size_t i{0}; i < records.size(); i += 3)
    {
        const float x{pos_dist(rng)};
        const float y{pos_dist(rng)};
        const nori::math::aabb2 box{{x, y}, {x + size_dist(rng), y + size_dist(rng)}};
        ASSERT_TRUE(tree.update(records[i].handle, box));
        records[i].bounds = box;
    }
    for (std::size_t i{1}; i < records.size(); i += 4)
    {
        ASSERT_TRUE(tree.remove(records[i].handle));
        records[i].alive = false;
    }

    // Compare AABB queries against brute-force reference
    for (int q{0}; q < 20; ++q)
    {
        const float qx{pos_dist(rng)};
        const float qy{pos_dist(rng)};
        const nori::math::aabb2 query_box{{qx, qy}, {qx + 60.0f, qy + 45.0f}};

        std::set<int> expected;
        for (const item_record& rec : records)
        {
            if (rec.alive && nori::math::intersects(query_box, rec.bounds))
            {
                expected.insert(rec.id);
            }
        }

        std::set<int> actual;
        tree.query(query_box, [&](int value)
        {
            EXPECT_TRUE(actual.insert(value).second);
        });
        EXPECT_EQ(actual, expected);
    }

    // Early exit support
    std::size_t stopped_count{0};
    tree.query(nori::math::aabb2{{-500.0f, -500.0f}, {500.0f, 500.0f}}, [&](int)
    {
        ++stopped_count;
        return stopped_count < 3u;
    });
    EXPECT_EQ(stopped_count, 3u);

    // Compare 2D raycasts against brute-force reference
    std::uniform_real_distribution<float> dir_dist{-1.0f, 1.0f};
    for (int r{0}; r < 20; ++r)
    {
        const nori::math::vec2 dir{dir_dist(rng), dir_dist(rng)};
        if (nori::math::length_squared(dir) < 0.01f)
        {
            continue;
        }
        const nori::math::ray2 ray{{pos_dist(rng), pos_dist(rng)}, dir};
        constexpr float max_distance{180.0f};

        std::set<int> expected;
        for (const item_record& rec : records)
        {
            if (rec.alive && nori::math::raycast(ray, rec.bounds, max_distance).has_value())
            {
                expected.insert(rec.id);
            }
        }

        std::set<int> actual_with_hit;
        tree.raycast(ray, max_distance, [&](int value, const nori::math::ray_hit2& hit)
        {
            EXPECT_GE(hit.distance, 0.0f);
            EXPECT_LE(hit.distance, max_distance);
            actual_with_hit.insert(value);
        });
        EXPECT_EQ(actual_with_hit, expected);

        std::set<int> actual_value_only;
        tree.raycast(ray, max_distance, [&](int value)
        {
            actual_value_only.insert(value);
        });
        EXPECT_EQ(actual_value_only, expected);
    }
}

TEST(bvh_test, bvh3_frustum_aabb_and_raycast_queries_match_brute_force)
{
    struct item_record
    {
        nori::math::bvh3<int>::handle handle;
        nori::math::aabb3 bounds;
        int id;
        bool alive;
    };

    nori::math::bvh3<int> tree{0.5f};
    std::vector<item_record> records;
    std::mt19937 rng{4242u};
    std::uniform_real_distribution<float> xy_dist{-25.0f, 25.0f};
    std::uniform_real_distribution<float> z_dist{-5.0f, 35.0f};
    std::uniform_real_distribution<float> size_dist{0.5f, 4.0f};

    for (int i{0}; i < 200; ++i)
    {
        const float x{xy_dist(rng)};
        const float y{xy_dist(rng)};
        const float z{z_dist(rng)};
        const nori::math::aabb3 box{{x, y, z}, {x + size_dist(rng), y + size_dist(rng), z + size_dist(rng)}};
        records.push_back({tree.insert(i, box), box, i, true});
    }

    for (std::size_t i{0}; i < records.size(); i += 5)
    {
        ASSERT_TRUE(tree.remove(records[i].handle));
        records[i].alive = false;
    }

    // Frustum culling check
    const nori::math::mat4 view{nori::math::look_at({0.0f, 2.0f, -3.0f}, {0.0f, 0.0f, 10.0f}, {0.0f, 1.0f, 0.0f})};
    const nori::math::mat4 proj{nori::math::perspective_fov(std::numbers::pi_v<float> * 0.4f, 16.0f / 9.0f, 1.0f, 25.0f)};
    const nori::math::frustum camera_frustum{nori::math::extract_frustum(view * proj)};

    std::set<int> expected_frustum;
    for (const item_record& rec : records)
    {
        if (rec.alive && nori::math::intersects(camera_frustum, rec.bounds))
        {
            expected_frustum.insert(rec.id);
        }
    }

    std::set<int> actual_frustum;
    tree.query(camera_frustum, [&](int value)
    {
        actual_frustum.insert(value);
    });
    EXPECT_EQ(actual_frustum, expected_frustum);
    EXPECT_FALSE(actual_frustum.empty());

    // 3D AABB & raycast checks
    const nori::math::aabb3 area{{-8.0f, -8.0f, 2.0f}, {8.0f, 8.0f, 18.0f}};
    std::set<int> expected_area;
    for (const item_record& rec : records)
    {
        if (rec.alive && nori::math::intersects(area, rec.bounds))
        {
            expected_area.insert(rec.id);
        }
    }
    std::set<int> actual_area;
    tree.query(area, [&](int value)
    {
        actual_area.insert(value);
    });
    EXPECT_EQ(actual_area, expected_area);

    const nori::math::ray3 ray{{0.0f, 0.0f, -10.0f}, {0.1f, 0.05f, 1.0f}};
    std::set<int> expected_ray;
    for (const item_record& rec : records)
    {
        if (rec.alive && nori::math::raycast(ray, rec.bounds).has_value())
        {
            expected_ray.insert(rec.id);
        }
    }
    std::set<int> actual_ray;
    tree.raycast(ray, [&](int value, const nori::math::ray_hit3&)
    {
        actual_ray.insert(value);
    });
    EXPECT_EQ(actual_ray, expected_ray);
}

TEST(bvh_test, supports_move_only_payloads_and_large_depth_stack)
{
    nori::math::bvh2<std::unique_ptr<int>> tree{0.0f};
    std::vector<nori::math::bvh2<std::unique_ptr<int>>::handle> handles;
    for (int i{0}; i < 128; ++i)
    {
        const float v{static_cast<float>(i)};
        handles.push_back(tree.insert(std::make_unique<int>(i), nori::math::aabb2{{v, 0.0f}, {v + 0.5f, 1.0f}}));
    }

    int sum{0};
    tree.query(nori::math::aabb2{{0.0f, 0.0f}, {10.0f, 1.0f}}, [&](const std::unique_ptr<int>& ptr)
    {
        sum += *ptr;
    });
    // indices 0..10 inclusive
    EXPECT_EQ(sum, 55);
    ASSERT_NE(tree.find(handles[42]), nullptr);
    EXPECT_EQ(**tree.find(handles[42]), 42);
}
} // namespace
