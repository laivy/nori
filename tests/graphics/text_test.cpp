#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <vector>

#include <Windows.h>

#include "graphics_test_helpers.hpp"

namespace
{
class text_test : public graphics_test_base
{
};

TEST_F(text_test, preserves_glyph_outline_inline_image_and_underline_order)
{
    std::array<wchar_t, MAX_PATH> windows_directory;
    const UINT length{GetWindowsDirectoryW(windows_directory.data(), static_cast<UINT>(windows_directory.size()))};
    ASSERT_GT(length, 0u);
    ASSERT_LT(length, windows_directory.size());
    const std::filesystem::path font_path{std::wstring_view{windows_directory.data(), length}};
    std::ifstream font_file{font_path / "Fonts" / "arial.ttf", std::ios::binary | std::ios::ate};
    if (!font_file)
    {
        GTEST_SKIP() << "Arial is unavailable";
    }
    const std::streamoff font_size{font_file.tellg()};
    ASSERT_GT(font_size, 0);
    std::vector<std::byte> font_bytes{static_cast<std::size_t>(font_size)};
    ASSERT_TRUE(font_file.seekg(0).read(reinterpret_cast<char*>(font_bytes.data()), font_size));
    const auto font{nori::graphics::text::create_font({font_bytes, 0})};
    ASSERT_TRUE(font);

    constexpr std::uint32_t width{144};
    constexpr std::uint32_t row_height{80};
    constexpr std::uint32_t height{3 * row_height};
    const auto target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, width, height, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    const auto transparent{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
    const auto opaque{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(target);
    ASSERT_TRUE(transparent);
    ASSERT_TRUE(opaque);

    constexpr std::array<std::byte, 4> transparent_pixel{};
    constexpr std::array blue_pixel{std::byte{0}, std::byte{0}, std::byte{255}, std::byte{255}};
    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(transparent->get(), {0, 0, 1, 1}, {transparent_pixel, 4}));
    ASSERT_TRUE(nori::graphics::update(opaque->get(), {0, 0, 1, 1}, {blue_pixel, 4}));
    const nori::graphics::text::layout_desc desc{.font = font->get(), .font_size = 48.0f, .color = {1.0f, 0.0f, 0.0f, 1.0f}};
    std::array<nori::graphics::text::item, 3> items{
        nori::graphics::text::span{"H", {.outline = nori::graphics::text::outline_desc{10.0f, {0.0f, 1.0f, 0.0f, 1.0f}}}},
        nori::graphics::text::inline_image{transparent->get(), {12.0f, 54.0f}},
        nori::graphics::text::span{"H", {.outline = nori::graphics::text::outline_desc{10.0f, {1.0f, 1.0f, 0.0f, 1.0f}}}}
    };
    const auto reference{nori::graphics::text::create_layout(desc, items)};
    std::get<nori::graphics::text::inline_image>(items[1]).texture = opaque->get();
    const auto with_image{nori::graphics::text::create_layout(desc, items)};
    std::get<nori::graphics::text::span>(items[0]).style_override.underline = true;
    const auto with_underline{nori::graphics::text::create_layout(desc, items)};
    ASSERT_TRUE(reference);
    ASSERT_TRUE(with_image);
    ASSERT_TRUE(with_underline);

    const std::array targets{nori::graphics::render_target_desc{target->get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::command_encoder* const commands{nori::graphics::begin_encode(pass)};
    constexpr nori::math::vec4 tint{1.0f, 1.0f, 1.0f, 1.0f};
    commands->draw_text({reference->get(), {16.0f, 4.0f}, tint});
    commands->draw_text({with_image->get(), {16.0f, 4.0f + row_height}, tint});
    commands->draw_text({with_underline->get(), {16.0f, 4.0f + 2 * row_height}, tint});
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    const auto request{nori::graphics::readback(target->get(), {0, 0, width, height})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request->get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.row_pitch, width * 4);
    ASSERT_EQ(pixels.value.data.size(), width * height * 4);
    const auto pixel_at = [&](std::uint32_t x, std::uint32_t y)
    {
        const std::size_t index{static_cast<std::size_t>(y) * pixels.value.row_pitch + x * 4};
        return std::array{pixels.value.data[index], pixels.value.data[index + 1], pixels.value.data[index + 2]};
    };

    constexpr std::array red{std::byte{255}, std::byte{0}, std::byte{0}};
    constexpr std::array green{std::byte{0}, std::byte{255}, std::byte{0}};
    constexpr std::array blue{std::byte{0}, std::byte{0}, std::byte{255}};
    constexpr std::array yellow{std::byte{255}, std::byte{255}, std::byte{0}};
    std::size_t glyph_pixels{0};
    std::size_t image_over_left_outline{0};
    std::size_t image_over_right_outline{0};
    std::size_t underline_over_outline{0};
    for (std::uint32_t y{0}; y < row_height; ++y)
    {
        for (std::uint32_t x{0}; x < width; ++x)
        {
            const std::array<std::byte, 3> base{pixel_at(x, y)};
            const std::array<std::byte, 3> image{pixel_at(x, y + row_height)};
            const std::array<std::byte, 3> underlined{pixel_at(x, y + 2 * row_height)};
            glyph_pixels += (base == red);
            image_over_left_outline += (base == green && image == blue);
            image_over_right_outline += (base == yellow && image == blue);
            underline_over_outline += (image == green && underlined == red);
        }
    }
    EXPECT_GT(glyph_pixels, 0u);
    EXPECT_GT(image_over_left_outline, 0u);
    EXPECT_GT(image_over_right_outline, 0u);
    EXPECT_GT(underline_over_outline, 0u);
}
} // namespace
