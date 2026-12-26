#include <numbers>

#include <gtest/gtest.h>

#include <nori/graphics.hpp>
#include <nori/math/matrix.hpp>

#include "../math/math_test_helpers.hpp"

namespace
{
namespace graphics = nori::graphics;
namespace math = nori::math;

TEST(viewport_test, maps_normalized_coordinates_to_top_left_screen_space)
{
    constexpr graphics::viewport view{{40, 20}, {640, 320}, {0.25f, 0.75f}};
    constexpr math::mat4 identity{math::mat4::identity};
    static_assert(graphics::project({-1, 1, 0}, identity, view) == math::vec3{40, 20, 0.25f});
    static_assert(graphics::project({1, -1, 1}, identity, view) == math::vec3{680, 340, 0.75f});
    static_assert(graphics::unproject({360, 180, 0.5f}, identity, view) == math::vec3{0, 0, 0.5f});
    static_assert(graphics::unproject({40, 340, 0.75f}, identity, view) == math::vec3{-1, -1, 1});
}

TEST(viewport_test, preserves_points_outside_the_viewport)
{
    constexpr graphics::viewport view{{0, 0}, {100, 200}, {0, 1}};
    constexpr math::vec3 point{-1.5f, -2.0f, 1.25f};
    constexpr math::vec3 screen{graphics::project(point, math::mat4::identity, view)};
    static_assert(screen == math::vec3{-25, 300, 1.25f});
    static_assert(graphics::unproject(screen, math::mat4::identity, view) == point);
}

TEST(viewport_test, maps_off_center_orthographic_coordinates_in_both_directions)
{
    constexpr graphics::viewport view{{10.5f, 5.5f}, {800, 600}, {0, 1}};
    const math::mat4 projection{math::orthographic_off_center(-1, 3, -2, 1, -2, 10)};
    const math::mat4 inverse_projection{math::inverse(projection)};
    math::test::expect_vector_near(graphics::project({0, 0, 1}, projection, view), {210.5f, 205.5f, 0.25f});
    math::test::expect_vector_near(graphics::unproject({210.5f, 205.5f, 0.25f}, inverse_projection, view), {0, 0, 1});
}

TEST(viewport_test, round_trips_world_points_with_perspective_and_reversed_depth)
{
    constexpr graphics::viewport view{{40, 20}, {640, 320}, {0.25f, 0.75f}};
    constexpr math::vec3 point{6, 4, 3};
    const math::mat4 camera{math::look_to({2, 3, 4}, {1, 0, 0}, {0, 1, 0})};
    for (const bool reversed : {false, true})
    {
        const float near_z{reversed ? 9.0f : 1.0f};
        const float far_z{reversed ? 1.0f : 9.0f};
        const math::mat4 projection{math::perspective_fov(std::numbers::pi_v<float> * 0.5f, 2.0f, near_z, far_z)};
        const math::mat4 view_projection{camera * projection};
        const math::vec3 screen{graphics::project(point, view_projection, view)};
        math::test::expect_vector_near(screen, {400, 140, reversed ? 0.328125f : 0.671875f});
        math::test::expect_vector_near(graphics::unproject(screen, math::inverse(view_projection), view), point);
    }
}

TEST(viewport_test, unprojects_the_same_screen_position_at_near_and_far_depths)
{
    constexpr graphics::viewport view{{0, 0}, {800, 400}, {0, 1}};
    const math::mat4 inverse_projection{math::inverse(math::perspective(4, 2, 1, 10))};
    math::test::expect_vector_near(graphics::unproject({600, 100, 0}, inverse_projection, view), {1, 0.5f, 1});
    math::test::expect_vector_near(graphics::unproject({600, 100, 1}, inverse_projection, view), {10, 5, 10});
}
} // namespace
