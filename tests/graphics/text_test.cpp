#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <span>
#include <string_view>
#include <vector>

#include <Windows.h>

#include <nori/resource/binary.hpp>
#include <nori/resource/operations.hpp>

#include "graphics_test_helpers.hpp"
#include "shader/glyph_effect_ps.hpp"

namespace
{
class text_test : public graphics_test_base
{
protected:
    void SetUp() override
    {
        graphics_test_base::SetUp();
        if (IsSkipped() || HasFatalFailure())
        {
            return;
        }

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
        font_bytes_.resize(static_cast<std::size_t>(font_size));
        ASSERT_TRUE(font_file.seekg(0).read(reinterpret_cast<char*>(font_bytes_.data()), font_size));
    }

    std::vector<std::byte> font_bytes_;
};

TEST_F(text_test, creates_font_from_binary_resource_and_rejects_other_types)
{
    ASSERT_TRUE(nori::resource::initialize());

    struct resource_guard
    {
        ~resource_guard()
        {
            nori::resource::shutdown();
        }
    };

    const resource_guard guard{};

    const nori::resource::handle root{nori::resource::create_root()};
    const auto font_source{nori::resource::create(root, "font", nori::resource::binary{font_bytes_})};
    ASSERT_TRUE(font_source);
    const nori::graphics::text::unique_font_handle font{nori::graphics::text::create_font(*font_source)};
    ASSERT_TRUE(font);

    const auto other_source{nori::resource::create(root, "other", nori::resource::empty)};
    ASSERT_TRUE(other_source);
    EXPECT_FALSE(nori::graphics::text::create_font(*other_source));
}

TEST_F(text_test, rejects_invalid_utf8_on_layout_creation_and_update)
{
    const nori::graphics::text::unique_font_handle font{nori::graphics::text::create_font({font_bytes_, 0})};
    ASSERT_TRUE(font);
    const nori::graphics::text::layout_desc desc{.font = font.get(), .font_size = 16.0f};
    constexpr std::string_view invalid{"\xFF"};
    EXPECT_FALSE(nori::graphics::text::create_layout(desc, invalid));

    const nori::graphics::text::unique_layout_handle label{nori::graphics::text::create_layout(desc, "H")};
    ASSERT_TRUE(label);
    EXPECT_EQ(nori::graphics::text::update(label.get(), invalid), std::unexpected{nori::graphics::error_code::invalid_argument});
}

TEST_F(text_test, updates_plain_and_rich_text_with_current_or_replaced_settings)
{
    const nori::graphics::text::unique_font_handle font{nori::graphics::text::create_font({font_bytes_, 0})};
    ASSERT_TRUE(font);

    const nori::graphics::text::layout_desc small{.font = font.get(), .font_size = 16.0f};
    const nori::graphics::text::layout_desc large{.font = font.get(), .font_size = 32.0f};
    const nori::graphics::text::unique_layout_handle label{nori::graphics::text::create_layout(small, "H")};
    ASSERT_TRUE(label);
    const float initial_width{nori::graphics::text::metrics(label.get()).width};
    EXPECT_GT(initial_width, 0.0f);

    const std::array<nori::graphics::text::item, 1> items{nori::graphics::text::span{"H", {}}};
    ASSERT_TRUE(nori::graphics::text::update(label.get(), large, items));
    const float large_width{nori::graphics::text::metrics(label.get()).width};
    EXPECT_GT(large_width, initial_width);

    ASSERT_TRUE(nori::graphics::text::update(label.get(), "HH"));
    EXPECT_GT(nori::graphics::text::metrics(label.get()).width, large_width);
    ASSERT_TRUE(nori::graphics::text::update(label.get(), items));
    EXPECT_FLOAT_EQ(nori::graphics::text::metrics(label.get()).width, large_width);

    ASSERT_TRUE(nori::graphics::text::update(label.get(), small, "H"));
    EXPECT_FLOAT_EQ(nori::graphics::text::metrics(label.get()).width, initial_width);
}

TEST_F(text_test, applies_glyph_effect_on_both_sides_of_an_unchanged_inline_image)
{
    const nori::graphics::text::unique_font_handle font{nori::graphics::text::create_font({font_bytes_, 0})};
    const nori::graphics::unique_shader_handle pixel_shader{nori::graphics::create_shader(std::as_bytes(std::span{glyph_effect_ps}))};
    ASSERT_TRUE(font);
    ASSERT_TRUE(pixel_shader);

    constexpr std::uint32_t width{128};
    constexpr std::uint32_t height{64};
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, width, height, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    const nori::graphics::unique_texture_handle image{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(target);
    ASSERT_TRUE(image);

    ASSERT_TRUE(nori::graphics::begin_frame());
    constexpr std::array blue{std::byte{0}, std::byte{0}, std::byte{255}, std::byte{255}};
    ASSERT_TRUE(nori::graphics::update(image.get(), {0, 0, 1, 1}, {blue, 4}));
    constexpr nori::math::vec2 image_size{24.0f, 32.0f};
    const std::array<nori::graphics::text::item, 3> items{
        nori::graphics::text::span{"H", {}},
        nori::graphics::text::inline_image{image.get(), image_size},
        nori::graphics::text::span{"H", {}}
    };
    const nori::graphics::text::unique_layout_handle label{nori::graphics::text::create_layout({.font = font.get(), .font_size = 40.0f, .color = {1.0f, 0.0f, 0.0f, 1.0f}}, items)};
    ASSERT_TRUE(label);

    const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    constexpr nori::math::vec4 green{0.0f, 1.0f, 0.0f, 1.0f};
    const nori::graphics::text::effect effect{.pixel_shader = pixel_shader.get(), .constants = std::as_bytes(std::span{&green, 1})};
    commands->draw_text({label.get(), {}, {1.0f, 1.0f, 1.0f, 1.0f}, effect});
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, width, height})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
    ASSERT_EQ(pixels.status, nori::graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.row_pitch, width * 4);
    ASSERT_EQ(pixels.value.data.size(), width * height * 4);
    const nori::graphics::text::layout_metrics metrics{nori::graphics::text::metrics(label.get())};
    const std::size_t center{static_cast<std::size_t>(metrics.width * 0.5f)};
    const std::size_t middle{static_cast<std::size_t>(metrics.first_baseline - image_size.y * 0.5f)};
    expect_pixel(pixels.value, center, middle, {0, 0, 255, 255});
    bool has_left_glyph{};
    bool has_right_glyph{};
    for (std::size_t y{0}; y < height; ++y)
    {
        for (std::size_t x{0}; x < width; ++x)
        {
            const std::size_t offset{y * pixels.value.row_pitch + x * 4};
            if (pixels.value.data[offset] == std::byte{0} && pixels.value.data[offset + 1] == std::byte{255} && pixels.value.data[offset + 2] == std::byte{0})
            {
                has_left_glyph |= x < center;
                has_right_glyph |= x > center;
            }
        }
    }
    EXPECT_TRUE(has_left_glyph);
    EXPECT_TRUE(has_right_glyph);
}

TEST_F(text_test, preserves_glyph_outline_inline_image_and_underline_order)
{
    const nori::graphics::text::unique_font_handle font{nori::graphics::text::create_font({font_bytes_, 0})};
    ASSERT_TRUE(font);

    constexpr std::uint32_t width{144};
    constexpr std::uint32_t row_height{80};
    constexpr std::uint32_t height{3 * row_height};
    const nori::graphics::unique_texture_handle target{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, width, height, 1, 1, nori::graphics::texture_usage::render_target | nori::graphics::texture_usage::copy_source})};
    const nori::graphics::unique_texture_handle transparent{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
    const nori::graphics::unique_texture_handle opaque{nori::graphics::create_texture({nori::graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, nori::graphics::texture_usage::shader_resource | nori::graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(target);
    ASSERT_TRUE(transparent);
    ASSERT_TRUE(opaque);

    constexpr std::array<std::byte, 4> transparent_pixel{};
    constexpr std::array blue_pixel{std::byte{0}, std::byte{0}, std::byte{255}, std::byte{255}};
    ASSERT_TRUE(nori::graphics::begin_frame());
    ASSERT_TRUE(nori::graphics::update(transparent.get(), {0, 0, 1, 1}, {transparent_pixel, 4}));
    ASSERT_TRUE(nori::graphics::update(opaque.get(), {0, 0, 1, 1}, {blue_pixel, 4}));
    const nori::graphics::text::layout_desc desc{.font = font.get(), .font_size = 48.0f, .color = {1.0f, 0.0f, 0.0f, 1.0f}};
    std::array<nori::graphics::text::item, 3> items{
        nori::graphics::text::span{"H", {.outline = nori::graphics::text::outline_desc{10.0f, {0.0f, 1.0f, 0.0f, 1.0f}}}},
        nori::graphics::text::inline_image{transparent.get(), {12.0f, 54.0f}},
        nori::graphics::text::span{"H", {.outline = nori::graphics::text::outline_desc{10.0f, {1.0f, 1.0f, 0.0f, 1.0f}}}}
    };
    const nori::graphics::text::unique_layout_handle reference{nori::graphics::text::create_layout(desc, items)};
    std::get<nori::graphics::text::inline_image>(items[1]).texture = opaque.get();
    const nori::graphics::text::unique_layout_handle with_image{nori::graphics::text::create_layout(desc, items)};
    std::get<nori::graphics::text::span>(items[0]).style_override.underline = true;
    const nori::graphics::text::unique_layout_handle with_underline{nori::graphics::text::create_layout(desc, items)};
    ASSERT_TRUE(reference);
    ASSERT_TRUE(with_image);
    ASSERT_TRUE(with_underline);

    const std::array targets{nori::graphics::render_target_desc{target.get(), {nori::graphics::begin_op::clear}, {nori::graphics::end_op::store}}};
    const nori::graphics::render_pass_handle pass{nori::graphics::begin_render_pass({.render_targets = targets})};
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
    constexpr nori::math::vec4 tint{1.0f, 1.0f, 1.0f, 1.0f};
    commands->draw_text({reference.get(), {16.0f, 4.0f}, tint});
    commands->draw_text({with_image.get(), {16.0f, 4.0f + row_height}, tint});
    commands->draw_text({with_underline.get(), {16.0f, 4.0f + 2 * row_height}, tint});
    nori::graphics::end_encode(commands);
    ASSERT_TRUE(nori::graphics::end_render_pass(pass));
    const nori::graphics::unique_readback_handle request{nori::graphics::readback(target.get(), {0, 0, width, height})};
    ASSERT_TRUE(request);
    const auto frame{nori::graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(nori::graphics::wait(*frame));

    const nori::graphics::readback_result pixels{nori::graphics::poll(request.get())};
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
