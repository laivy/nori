#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "graphics_test_helpers.hpp"

namespace
{
constexpr nori::math::vec4 red{1, 0, 0, 1};
constexpr nori::math::vec4 green{0, 1, 0, 1};
constexpr nori::math::vec4 blue{0, 0, 1, 1};

class primitive_test : public graphics_test_base
{
protected:
    template <typename Draw>
    void render(std::uint32_t width, std::uint32_t height, Draw draw)
    {
        const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, width, height, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
        ASSERT_TRUE(target);
        ASSERT_TRUE(nori::graphics::begin_frame());
        const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
        const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
        nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
        draw(*commands);
        nori::graphics::end_encode(commands);
        ASSERT_TRUE(nori::graphics::end_render_pass(pass));
        const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, width, height})};
        ASSERT_TRUE(request);
        const auto frame{nori::graphics::end_frame()};
        ASSERT_TRUE(frame);
        ASSERT_TRUE(nori::graphics::wait(*frame));
        nori::graphics::readback_result result{nori::graphics::poll(request.get())};
        ASSERT_EQ(result.status, nori::graphics::readback_status::ready);
        pixels_ = std::move(result.value);
    }

    void expect_pixel(std::size_t x, std::size_t y, std::array<int, 4> expected) const
    {
        graphics_test_base::expect_pixel(pixels_, x, y, expected);
    }

private:
    nori::graphics::texture_readback pixels_;
};

TEST_F(primitive_test, preserves_instance_order_line_coverage_and_scissor_across_batches)
{
    constexpr std::uint32_t width{260};
    ASSERT_NO_FATAL_FAILURE(render(width, 3, [](nori::graphics::render_encoder& commands)
    {
        for (std::uint32_t x{0}; x < width; ++x)
        {
            commands.draw_rect({{static_cast<float>(x), 0}, {1, 3}, x % 2 == 0 ? blue : green});
        }
        commands.draw_line({{-1000000, 1}, {1000000, 1}, 1, red});
        commands.draw_rect({{1, 0}, {1, 1}, blue});
        commands.draw_line({{0, 0}, {0, 0}, 4, red});
        commands.draw_line({{0, 1}, {260, 1}, 0, red});
        commands.set_scissor_rect({259, 2, 1, 1});
        commands.draw_rect({{0, 0}, {260, 3}, red});
    }));
    expect_pixel(0, 0, {128, 0, 128, 255});
    expect_pixel(1, 0, {0, 0, 255, 255});
    expect_pixel(255, 1, {128, 128, 0, 255});
    expect_pixel(256, 1, {128, 0, 128, 255});
    expect_pixel(258, 2, {0, 0, 255, 255});
    expect_pixel(259, 2, {255, 0, 0, 255});
}

TEST_F(primitive_test, intersects_nested_clips_and_restores_each_parent_in_draw_order)
{
    ASSERT_NO_FATAL_FAILURE(render(12, 8, [](nori::graphics::render_encoder& commands)
    {
        commands.push_clip_rect({2, 1, 8, 6});
        commands.push_clip_rect({5, 0, 7, 5});
        commands.draw_rect({.size = {12, 8}, .color = red});
        commands.push_clip_rect({0, 0, 5, 8});
        commands.push_clip_rect({0, 0, 12, 8});
        commands.draw_rect({.size = {12, 8}, .color = blue});
        commands.pop_clip_rect();
        commands.pop_clip_rect();
        commands.draw_rect({{0, 4}, {12, 4}, green});
        commands.pop_clip_rect();
        commands.draw_rect({{0, 5}, {12, 3}, red});
        commands.pop_clip_rect();
        commands.draw_rect({{0, 7}, {12, 1}, blue});
    }));
    expect_pixel(5, 0, {});
    expect_pixel(4, 1, {});
    expect_pixel(5, 1, {255, 0, 0, 255});
    expect_pixel(9, 3, {255, 0, 0, 255});
    expect_pixel(10, 3, {});
    expect_pixel(4, 4, {});
    expect_pixel(5, 4, {0, 255, 0, 255});
    expect_pixel(1, 6, {});
    expect_pixel(2, 6, {255, 0, 0, 255});
    expect_pixel(11, 7, {0, 0, 255, 255});
}

TEST_F(primitive_test, bounds_clips_to_the_target_without_overflow_and_resets_on_begin_encode)
{
    ASSERT_NO_FATAL_FAILURE(render(8, 4, [](nori::graphics::render_encoder& commands)
    {
        constexpr std::uint32_t maximum{std::numeric_limits<std::uint32_t>::max()};
        commands.push_clip_rect({2, 1, maximum, maximum});
        commands.push_clip_rect({3, 0, maximum, 4});
        commands.draw_rect({.size = {8, 4}, .color = green});
        commands.pop_clip_rect();
        commands.push_clip_rect({maximum, 0, 8, 4});
        commands.draw_rect({.size = {8, 4}, .color = red});
        commands.pop_clip_rect();
        commands.push_clip_rect({2, 1, 0, 3});
        commands.draw_rect({.size = {8, 4}, .color = blue});
    }));
    expect_pixel(2, 1, {});
    expect_pixel(3, 0, {});
    expect_pixel(3, 1, {0, 255, 0, 255});
    expect_pixel(7, 3, {0, 255, 0, 255});

    ASSERT_NO_FATAL_FAILURE(render(8, 4, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_rect({.size = {8, 4}, .color = red});
    }));
    expect_pixel(0, 0, {255, 0, 0, 255});
    expect_pixel(7, 3, {255, 0, 0, 255});
}

TEST_F(primitive_test, antialiases_filled_shapes_at_curves_and_fractional_edges)
{
    ASSERT_NO_FATAL_FAILURE(render(48, 16, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_circle({.center = {6.5f, 6.5f}, .radius = 5, .color = red});
        commands.draw_ellipse({.center = {20.5f, 6.5f}, .radii = {6, 3}, .color = green});
        commands.draw_rounded_rect({.position = {28.5f, 1.5f}, .size = {14, 10}, .radius = 5, .color = blue});
        commands.draw_rect({.position = {44.25f, 1}, .size = {2, 2}, .color = red});
    }));
    expect_pixel(6, 6, {255, 0, 0, 255});
    expect_pixel(9, 10, {128, 0, 0, 128});
    expect_pixel(11, 10, {});
    expect_pixel(25, 6, {0, 255, 0, 255});
    expect_pixel(20, 9, {0, 128, 0, 128});
    expect_pixel(20, 10, {});
    expect_pixel(28, 1, {});
    expect_pixel(30, 2, {0, 0, 128, 128});
    expect_pixel(35, 2, {0, 0, 255, 255});
    expect_pixel(44, 1, {191, 0, 0, 191});
    expect_pixel(46, 1, {64, 0, 0, 64});
}

TEST_F(primitive_test, draws_inward_outlines_with_transparent_interiors)
{
    ASSERT_NO_FATAL_FAILURE(render(48, 12, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_circle({.center = {5.5f, 5.5f}, .radius = 5, .color = red, .outline_width = 2});
        commands.draw_ellipse({.center = {17.5f, 5.5f}, .radii = {5, 3}, .color = green, .outline_width = 2});
        commands.draw_rect({.position = {24, 1}, .size = {10, 10}, .color = blue, .outline_width = 1.5f});
        commands.draw_rounded_rect({.position = {36.5f, 0.5f}, .size = {10, 10}, .radius = 4, .color = red, .outline_width = 2});
    }));
    expect_pixel(5, 5, {});
    expect_pixel(8, 5, {128, 0, 0, 128});
    expect_pixel(9, 5, {255, 0, 0, 255});
    expect_pixel(10, 5, {128, 0, 0, 128});
    expect_pixel(11, 5, {});
    expect_pixel(17, 5, {});
    expect_pixel(17, 7, {0, 255, 0, 255});
    expect_pixel(21, 5, {0, 255, 0, 255});
    expect_pixel(24, 1, {0, 0, 255, 255});
    expect_pixel(25, 5, {0, 0, 128, 128});
    expect_pixel(26, 5, {});
    expect_pixel(36, 0, {});
    expect_pixel(38, 2, {255, 0, 0, 255});
    expect_pixel(41, 5, {});
}

TEST_F(primitive_test, handles_empty_shapes_and_clamps_corner_radius_and_outline)
{
    ASSERT_NO_FATAL_FAILURE(render(16, 8, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_rounded_rect({.size = {8, 8}, .radius = 20, .color = red, .outline_width = 5});
        commands.draw_ellipse({.center = {12, 4}, .radii = {4, 2}, .color = blue, .outline_width = 2});
        commands.draw_circle({.center = {4.5f, 4.5f}, .radius = 0, .color = green});
        commands.draw_ellipse({.center = {4.5f, 4.5f}, .radii = {4, 0}, .color = green});
        commands.draw_rect({.position = {4.5f, 0}, .size = {0, 8}, .color = green, .outline_width = 1});
    }));
    expect_pixel(0, 0, {});
    expect_pixel(4, 4, {255, 0, 0, 255});
    expect_pixel(12, 4, {0, 0, 255, 255});
}

TEST_F(primitive_test, scales_antialiasing_to_the_viewport_and_blends_in_draw_order)
{
    ASSERT_NO_FATAL_FAILURE(render(16, 8, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_rect({.size = {16, 8}, .color = blue});
        commands.set_viewport({.position = {2, 0}, .size = {8, 8}, .depth_range = {0, 1}});
        commands.set_scissor_rect({3, 0, 7, 8});
        commands.draw_circle({.center = {8, 4.5f}, .radius = 6.5f, .color = {1, 0, 0, 0.5f}});
    }));
    expect_pixel(2, 4, {0, 0, 255, 255});
    expect_pixel(6, 4, {128, 0, 128, 255});
    expect_pixel(9, 4, {32, 0, 223, 255});
}

TEST_F(primitive_test, draws_triangles_and_copies_convex_polygons_in_either_winding)
{
    ASSERT_NO_FATAL_FAILURE(render(42, 14, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_triangle({{1, 1}, {1, 12}, {12, 1}, red});
        std::array<nori::math::vec2, 5> points{{{15, 1}, {24, 1}, {27, 6}, {24, 12}, {15, 12}}};
        commands.draw_polygon({points, green, 1.5f});
        points = {{{29, 1}, {29, 12}, {40, 12}, {40, 1}, {29, 1}}};
        commands.draw_polygon({points, blue});
        points.fill({});
    }));
    expect_pixel(2, 2, {255, 0, 0, 255});
    expect_pixel(6, 6, {128, 0, 0, 128});
    expect_pixel(9, 9, {});
    expect_pixel(15, 5, {0, 255, 0, 255});
    expect_pixel(16, 5, {0, 128, 0, 128});
    expect_pixel(20, 5, {});
    expect_pixel(26, 2, {});
    expect_pixel(34, 6, {0, 0, 255, 255});
}

TEST_F(primitive_test, ignores_degenerate_paths_and_fills_exhausted_outlines)
{
    ASSERT_NO_FATAL_FAILURE(render(28, 12, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_triangle({{1, 1}, {11, 1}, {1, 11}, red, 1});
        constexpr std::array<nori::math::vec2, 4> box{{{15, 1}, {25, 1}, {25, 11}, {15, 11}}};
        commands.draw_polygon({box, green, 6});
        constexpr std::array<nori::math::vec2, 4> tilted{{{19.5f, 1}, {25.5f, 9}, {21.5f, 12}, {15.5f, 4}}};
        commands.draw_polygon({tilted, red, 2.5f});
        commands.draw_polygon({std::span{box}.first(2), blue});
        commands.draw_triangle({{0, 0}, {12, 12}, {6, 6}, blue});
        commands.draw_polyline({{}, 4, blue});
        commands.draw_polyline({box, 0, blue});
        constexpr std::array<nori::math::vec2, 3> same{{{5, 5}, {5, 5}, {5, 5}}};
        commands.draw_polyline({same, 6, blue, nori::graphics::line_cap::round});
    }));
    expect_pixel(1, 4, {255, 0, 0, 255});
    expect_pixel(4, 4, {});
    expect_pixel(15, 1, {0, 255, 0, 255});
    expect_pixel(20, 6, {255, 0, 0, 255});
}

TEST_F(primitive_test, applies_butt_square_and_round_caps_to_lines_and_polylines)
{
    ASSERT_NO_FATAL_FAILURE(render(24, 48, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_line({{6, 6}, {18, 6}, 8, red});
        commands.draw_line({{6, 18}, {18, 18}, 8, green, nori::graphics::line_cap::square});
        commands.draw_line({{6, 30}, {18, 30}, 8, blue, nori::graphics::line_cap::round});
        constexpr std::array<nori::math::vec2, 4> points{{{6, 42}, {12, 42}, {12, 42}, {18, 42}}};
        commands.draw_polyline({points, 8, red, nori::graphics::line_cap::round});
    }));
    expect_pixel(5, 5, {});
    expect_pixel(6, 5, {255, 0, 0, 255});
    expect_pixel(2, 14, {0, 255, 0, 255});
    expect_pixel(21, 21, {0, 255, 0, 255});
    expect_pixel(2, 26, {});
    expect_pixel(2, 29, {0, 0, 232, 232});
    expect_pixel(21, 33, {});
    expect_pixel(2, 38, {});
    expect_pixel(2, 41, {232, 0, 0, 232});
    expect_pixel(12, 42, {255, 0, 0, 255});
    expect_pixel(21, 45, {});
}

TEST_F(primitive_test, distinguishes_joins_and_blends_each_stroke_once)
{
    ASSERT_NO_FATAL_FAILURE(render(60, 24, [](nori::graphics::render_encoder& commands)
    {
        const auto corner = [&](float x, nori::graphics::line_join join)
        {
            const std::array<nori::math::vec2, 3> points{{{x - 10, 12}, {x, 12}, {x, 22}}};
            commands.draw_polyline({.points = points, .width = 10, .color = {1, 0, 0, 0.5f}, .join = join});
        };
        corner(12, nori::graphics::line_join::miter);
        corner(32, nori::graphics::line_join::bevel);
        corner(52, nori::graphics::line_join::round);
    }));
    expect_pixel(9, 14, {128, 0, 0, 128});
    expect_pixel(16, 7, {128, 0, 0, 128});
    expect_pixel(34, 9, {64, 0, 0, 64});
    expect_pixel(34, 8, {});
    expect_pixel(54, 8, {128, 0, 0, 128});
    expect_pixel(56, 7, {});
}

TEST_F(primitive_test, preserves_long_paths_across_batches_and_viewport_changes)
{
    ASSERT_NO_FATAL_FAILURE(render(32, 16, [](nori::graphics::render_encoder& commands)
    {
        std::array<nori::math::vec2, 301> points;
        for (std::size_t i{0}; i < points.size(); ++i)
        {
            points[i] = {static_cast<float>(i) * 0.1f, 4.5f};
        }
        commands.draw_polyline({points, 1, red, nori::graphics::line_cap::square, nori::graphics::line_join::bevel});
        for (int i{0}; i < 256; ++i)
        {
            commands.draw_triangle({{0, 8}, {8, 8}, {0, 16}, green});
        }
        commands.set_viewport({.position = {8, 0}, .size = {16, 16}, .depth_range = {0, 1}});
        commands.set_scissor_rect({11, 0, 12, 16});
        constexpr std::array<nori::math::vec2, 3> elbow{{{2, 12}, {24, 12}, {24, 2}}};
        commands.draw_polyline({elbow, 2, blue});
    }));
    expect_pixel(0, 4, {255, 0, 0, 255});
    expect_pixel(22, 4, {255, 0, 0, 255});
    expect_pixel(30, 4, {128, 0, 0, 128});
    expect_pixel(1, 10, {0, 255, 0, 255});
    expect_pixel(10, 12, {});
    expect_pixel(11, 12, {0, 0, 255, 255});
    expect_pixel(19, 4, {128, 0, 128, 255});
    expect_pixel(20, 7, {0, 0, 128, 128});
}

TEST_F(primitive_test, composes_nested_transforms_and_restores_each_level_in_draw_order)
{
    ASSERT_NO_FATAL_FAILURE(render(24, 16, [](nori::graphics::render_encoder& commands)
    {
        commands.push_transform(nori::math::translation_matrix_2d({10, 2}));
        commands.push_transform(nori::math::scale_matrix_2d({2, 3}));
        commands.draw_rect({{1, 1}, {2, 2}, red});
        commands.pop_transform();
        commands.draw_rect({{1, 1}, {2, 2}, green});
        commands.pop_transform();
        commands.push_transform(nori::math::scale_matrix_2d({0, 1}));
        commands.draw_circle({{4, 4}, 40, green});
        commands.pop_transform();
        commands.draw_rect({{1, 1}, {2, 2}, blue});
    }));
    expect_pixel(12, 5, {255, 0, 0, 255});
    expect_pixel(15, 10, {255, 0, 0, 255});
    expect_pixel(16, 10, {});
    expect_pixel(11, 3, {0, 255, 0, 255});
    expect_pixel(12, 4, {0, 255, 0, 255});
    expect_pixel(1, 1, {0, 0, 255, 255});
    expect_pixel(22, 10, {});
}

TEST_F(primitive_test, clips_translated_paths_and_lines_in_local_coordinates)
{
    ASSERT_NO_FATAL_FAILURE(render(24, 16, [](nori::graphics::render_encoder& commands)
    {
        commands.push_transform(nori::math::translation_matrix_2d({-100, -50}));
        constexpr std::array<nori::math::vec2, 4> box{{{102, 52}, {110, 52}, {110, 58}, {102, 58}}};
        commands.draw_polygon({box, red, 1});
        commands.draw_line({{-1000000, 62}, {1000000, 62}, 2, green});
        commands.set_scissor_rect({14, 0, 8, 16});
        constexpr std::array<nori::math::vec2, 3> elbow{{{112, 54}, {119, 54}, {119, 58}}};
        commands.draw_polyline({elbow, 2, blue});
        commands.pop_transform();
    }));
    expect_pixel(2, 4, {255, 0, 0, 255});
    expect_pixel(3, 4, {});
    expect_pixel(0, 11, {0, 255, 0, 255});
    expect_pixel(23, 12, {0, 255, 0, 255});
    expect_pixel(13, 4, {});
    expect_pixel(14, 4, {0, 0, 255, 255});
    expect_pixel(19, 7, {0, 0, 255, 255});
}

TEST_F(primitive_test, antialiases_rotated_edges_and_nonuniformly_scaled_curves)
{
    ASSERT_NO_FATAL_FAILURE(render(36, 16, [](nori::graphics::render_encoder& commands)
    {
        commands.push_transform({1, 1, -1, 1, 9.25f, 2});
        commands.draw_triangle({{0, 0}, {6, 0}, {6, 6}, red});
        commands.pop_transform();
        commands.push_transform(nori::math::scale_matrix_2d({2, 1}, {25.5f, 7.5f}));
        commands.draw_circle({{25.5f, 7.5f}, 4, green, 1});
        commands.pop_transform();
    }));
    expect_pixel(8, 8, {});
    expect_pixel(9, 8, {191, 0, 0, 191});
    expect_pixel(10, 8, {255, 0, 0, 255});
    expect_pixel(25, 7, {});
    expect_pixel(32, 7, {0, 255, 0, 255});
    expect_pixel(33, 7, {0, 128, 0, 128});
    expect_pixel(25, 11, {0, 128, 0, 128});
}

TEST_F(primitive_test, starts_each_encoding_at_identity_and_applies_the_viewport_after_the_transform)
{
    ASSERT_NO_FATAL_FAILURE(render(24, 12, [](nori::graphics::render_encoder& commands)
    {
        commands.set_viewport({.position = {2, 0}, .size = {12, 12}, .depth_range = {0, 1}});
        commands.push_transform(nori::math::translation_matrix_2d({12, 0}));
        commands.draw_rounded_rect({{0, 2}, {8, 8}, 2, green});
    }));
    expect_pixel(7, 5, {});
    expect_pixel(8, 5, {0, 255, 0, 255});
    expect_pixel(11, 5, {0, 255, 0, 255});
    expect_pixel(12, 5, {});

    ASSERT_NO_FATAL_FAILURE(render(24, 12, [](nori::graphics::render_encoder& commands)
    {
        commands.draw_ellipse({{4, 5}, {3, 2}, blue});
    }));
    expect_pixel(4, 5, {0, 0, 255, 255});
    expect_pixel(16, 5, {});
}
} // namespace
