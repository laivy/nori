#include <memory>
#include <random>
#include <set>
#include <vector>

#include <gtest/gtest.h>

#include <nori/math.hpp>

namespace
{
TEST(hash_grid_test, lifecycle_crud_points_and_validation)
{
    nori::math::hash_grid2<int> invalid_grid{-5.0f};
    EXPECT_FLOAT_EQ(invalid_grid.cell_size(), 1.0f);

    nori::math::hash_grid2<int> grid{10.0f};
    EXPECT_FLOAT_EQ(grid.cell_size(), 10.0f);
    EXPECT_TRUE(grid.empty());
    EXPECT_EQ(grid.size(), 0u);

    EXPECT_FALSE(grid.insert(1, nori::math::aabb2{{5.0f, 0.0f}, {1.0f, 2.0f}}));

    const auto h_box{grid.insert(10, nori::math::aabb2{{-5.0f, -5.0f}, {15.0f, 15.0f}})};
    const auto h_pt{grid.insert(20, nori::math::vec2{25.0f, 25.0f})};
    EXPECT_TRUE(h_box);
    EXPECT_TRUE(h_pt);
    EXPECT_EQ(grid.size(), 2u);
    EXPECT_EQ(*grid.find(h_box), 10);
    EXPECT_EQ(grid.bounds(h_pt), (nori::math::aabb2{{25.0f, 25.0f}, {25.0f, 25.0f}}));

    // Same-cell update + cross-cell update
    EXPECT_FALSE(grid.update(h_pt, nori::math::aabb2{{2.0f, 0.0f}, {1.0f, 2.0f}}));
    EXPECT_TRUE(grid.update(h_pt, nori::math::vec2{28.0f, 22.0f}));
    EXPECT_TRUE(grid.update(h_pt, nori::math::vec2{-25.0f, -15.0f}));
    EXPECT_EQ(grid.bounds(h_pt), (nori::math::aabb2{{-25.0f, -15.0f}, {-25.0f, -15.0f}}));

    EXPECT_TRUE(grid.remove(h_pt));
    EXPECT_FALSE(grid.remove(h_pt));
    EXPECT_FALSE(grid.contains(h_pt));
    EXPECT_EQ(grid.find(h_pt), nullptr);
    EXPECT_FALSE(grid.bounds(h_pt).has_value());

    grid.clear();
    EXPECT_TRUE(grid.empty());
    EXPECT_FALSE(grid.contains(h_box));
}

TEST(hash_grid_test, multi_cell_entries_are_deduplicated_across_aabb_and_circle_queries)
{
    nori::math::hash_grid2<int> grid{8.0f};
    // Spans cells [-2, 2] x [-2, 2] (25 cells)
    grid.insert(42, nori::math::aabb2{{-10.0f, -10.0f}, {18.0f, 18.0f}});

    std::vector<int> box_hits;
    grid.query(nori::math::aabb2{{-12.0f, -12.0f}, {20.0f, 20.0f}}, [&](int value)
    {
        box_hits.push_back(value);
    });
    ASSERT_EQ(box_hits.size(), 1u);
    EXPECT_EQ(box_hits[0], 42);

    std::vector<int> circle_hits;
    grid.query(nori::math::circle{{0.0f, 0.0f}, 25.0f}, [&](int value)
    {
        circle_hits.push_back(value);
    });
    ASSERT_EQ(circle_hits.size(), 1u);
    EXPECT_EQ(circle_hits[0], 42);
}

TEST(hash_grid_test, queries_match_brute_force_and_support_early_exit_and_nesting)
{
    struct item_record
    {
        nori::math::hash_grid2<int>::handle handle;
        nori::math::aabb2 bounds;
        int id;
        bool alive;
    };

    nori::math::hash_grid2<int> grid{12.0f};
    std::vector<item_record> records;
    std::mt19937 rng{9001u};
    std::uniform_real_distribution<float> pos_dist{-150.0f, 150.0f};
    std::uniform_real_distribution<float> size_dist{0.0f, 28.0f};

    for (int i{0}; i < 300; ++i)
    {
        const float x{pos_dist(rng)};
        const float y{pos_dist(rng)};
        const nori::math::aabb2 box{{x, y}, {x + size_dist(rng), y + size_dist(rng)}};
        records.push_back({grid.insert(i, box), box, i, true});
    }

    for (std::size_t i{0}; i < records.size(); i += 3)
    {
        const float x{pos_dist(rng)};
        const float y{pos_dist(rng)};
        const nori::math::aabb2 box{{x, y}, {x + size_dist(rng), y + size_dist(rng)}};
        ASSERT_TRUE(grid.update(records[i].handle, box));
        records[i].bounds = box;
    }
    for (std::size_t i{2}; i < records.size(); i += 5)
    {
        ASSERT_TRUE(grid.remove(records[i].handle));
        records[i].alive = false;
    }

    // Compare AABB queries against brute-force
    for (int q{0}; q < 20; ++q)
    {
        const float qx{pos_dist(rng)};
        const float qy{pos_dist(rng)};
        const nori::math::aabb2 area{{qx, qy}, {qx + 40.0f, qy + 35.0f}};

        std::set<int> expected;
        for (const item_record& rec : records)
        {
            if (rec.alive && nori::math::intersects(area, rec.bounds))
            {
                expected.insert(rec.id);
            }
        }

        std::set<int> actual;
        grid.query(area, [&](int value)
        {
            EXPECT_TRUE(actual.insert(value).second);
        });
        EXPECT_EQ(actual, expected);
    }

    // Compare circle queries against brute-force (negative radius returns nothing)
    int negative_circle_calls{0};
    grid.query(nori::math::circle{{0.0f, 0.0f}, -1.0f}, [&](int)
    {
        ++negative_circle_calls;
    });
    EXPECT_EQ(negative_circle_calls, 0);

    for (int q{0}; q < 20; ++q)
    {
        const nori::math::circle area{{pos_dist(rng), pos_dist(rng)}, 36.0f};
        std::set<int> expected;
        for (const item_record& rec : records)
        {
            if (rec.alive && nori::math::intersects(area, rec.bounds))
            {
                expected.insert(rec.id);
            }
        }

        std::set<int> actual;
        grid.query(area, [&](int value)
        {
            EXPECT_TRUE(actual.insert(value).second);
        });
        EXPECT_EQ(actual, expected);
    }

    // Nested query inside outer query must not corrupt outer deduplication
    const nori::math::aabb2 outer_box{{-80.0f, -80.0f}, {80.0f, 80.0f}};
    const nori::math::circle inner_circle{{0.0f, 0.0f}, 45.0f};
    std::set<int> expected_outer;
    std::set<int> expected_inner;
    for (const item_record& rec : records)
    {
        if (rec.alive && nori::math::intersects(outer_box, rec.bounds))
        {
            expected_outer.insert(rec.id);
        }
        if (rec.alive && nori::math::intersects(inner_circle, rec.bounds))
        {
            expected_inner.insert(rec.id);
        }
    }

    std::set<int> actual_outer;
    grid.query(outer_box, [&](int outer_value)
    {
        EXPECT_TRUE(actual_outer.insert(outer_value).second);
        if (actual_outer.size() == 1u)
        {
            std::set<int> actual_inner;
            grid.query(inner_circle, [&](int inner_value)
            {
                EXPECT_TRUE(actual_inner.insert(inner_value).second);
            });
            EXPECT_EQ(actual_inner, expected_inner);
        }
    });
    EXPECT_EQ(actual_outer, expected_outer);

    // Early exit
    std::size_t stopped{0};
    grid.query(outer_box, [&](int)
    {
        ++stopped;
        return stopped < 4u;
    });
    EXPECT_EQ(stopped, 4u);
}

TEST(hash_grid_test, supports_move_only_payloads)
{
    nori::math::hash_grid2<std::unique_ptr<int>> grid{10.0f};
    const auto h{grid.insert(std::make_unique<int>(99), nori::math::vec2{3.0f, 4.0f})};
    ASSERT_TRUE(h);

    int observed{0};
    grid.query(nori::math::circle{{0.0f, 0.0f}, 6.0f}, [&](const std::unique_ptr<int>& ptr)
    {
        observed = *ptr;
    });
    EXPECT_EQ(observed, 99);
}
} // namespace
