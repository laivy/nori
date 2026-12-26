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
    namespace graphics = nori::graphics;
    namespace resource = nori::resource;
    ASSERT_TRUE(resource::initialize());
    struct resource_guard
    {
        ~resource_guard()
        {
            resource::shutdown();
        }
    };
    const resource_guard guard{};

    const resource::handle root{resource::create_root()};
    const auto font_source{resource::create(root, "font", resource::binary{font_bytes_})};
    ASSERT_TRUE(font_source);
    const auto font{graphics::text::create_font(*font_source)};
    ASSERT_TRUE(font);

    const auto other_source{resource::create(root, "other", resource::empty)};
    ASSERT_TRUE(other_source);
    EXPECT_EQ(graphics::text::create_font(*other_source), std::unexpected{graphics::error_code::invalid_argument});
}

TEST_F(text_test, updates_plain_and_rich_text_with_current_or_replaced_settings)
{
    namespace text = nori::graphics::text;
    const auto font{text::create_font({font_bytes_, 0})};
    ASSERT_TRUE(font);

    const text::layout_desc small{.font = font->get(), .font_size = 16.0f};
    const text::layout_desc large{.font = font->get(), .font_size = 32.0f};
    const auto label{text::create_layout(small, "H")};
    ASSERT_TRUE(label);
    const float initial_width{text::metrics(label->get()).width};
    EXPECT_GT(initial_width, 0.0f);

    const std::array<text::item, 1> items{text::span{"H", {}}};
    ASSERT_TRUE(text::update(label->get(), large, items));
    const float large_width{text::metrics(label->get()).width};
    EXPECT_GT(large_width, initial_width);

    ASSERT_TRUE(text::update(label->get(), "HH"));
    EXPECT_GT(text::metrics(label->get()).width, large_width);
    ASSERT_TRUE(text::update(label->get(), items));
    EXPECT_FLOAT_EQ(text::metrics(label->get()).width, large_width);

    ASSERT_TRUE(text::update(label->get(), small, "H"));
    EXPECT_FLOAT_EQ(text::metrics(label->get()).width, initial_width);
}

TEST_F(text_test, applies_glyph_effect_on_both_sides_of_an_unchanged_inline_image)
{
    namespace graphics = nori::graphics;
    namespace text = graphics::text;
    const auto font{text::create_font({font_bytes_, 0})};
    const graphics::unique_shader_handle pixel_shader{graphics::create_shader(std::as_bytes(std::span{glyph_effect_ps}))};
    ASSERT_TRUE(font);
    ASSERT_TRUE(pixel_shader);

    constexpr std::uint32_t width{128};
    constexpr std::uint32_t height{64};
    const auto target{graphics::create_texture({graphics::texture_format::rgba8_unorm, width, height, 1, 1, graphics::texture_usage::render_target | graphics::texture_usage::copy_source})};
    const auto image{graphics::create_texture({graphics::texture_format::rgba8_unorm, 1, 1, 1, 1, graphics::texture_usage::shader_resource | graphics::texture_usage::copy_destination})};
    ASSERT_TRUE(target);
    ASSERT_TRUE(image);

    ASSERT_TRUE(graphics::begin_frame());
    constexpr std::array blue{std::byte{0}, std::byte{0}, std::byte{255}, std::byte{255}};
    ASSERT_TRUE(graphics::update(image->get(), {0, 0, 1, 1}, {blue, 4}));
    constexpr nori::math::vec2 image_size{24.0f, 32.0f};
    const std::array<text::item, 3> items{
        text::span{"H", {}},
        text::inline_image{image->get(), image_size},
        text::span{"H", {}}
    };
    const auto label{text::create_layout({.font = font->get(), .font_size = 40.0f, .color = {1.0f, 0.0f, 0.0f, 1.0f}}, items)};
    ASSERT_TRUE(label);

    const std::array targets{graphics::render_target_desc{target->get(), {graphics::begin_op::clear}, {graphics::end_op::store}}};
    const graphics::render_pass_handle pass{graphics::begin_render_pass({.render_targets = targets})};
    graphics::render_encoder* const commands{graphics::begin_encode(pass)};
    ASSERT_NE(commands, nullptr);
    constexpr nori::math::vec4 green{0.0f, 1.0f, 0.0f, 1.0f};
    const text::effect effect{.pixel_shader = pixel_shader.get(), .constants = std::as_bytes(std::span{&green, 1})};
    commands->draw_text({label->get(), {}, {1.0f, 1.0f, 1.0f, 1.0f}, effect});
    graphics::end_encode(commands);
    ASSERT_TRUE(graphics::end_render_pass(pass));
    const auto request{graphics::readback(target->get(), {0, 0, width, height})};
    ASSERT_TRUE(request);
    const auto frame{graphics::end_frame()};
    ASSERT_TRUE(frame);
    ASSERT_TRUE(graphics::wait(*frame));

    const graphics::readback_result pixels{graphics::poll(request->get())};
    ASSERT_EQ(pixels.status, graphics::readback_status::ready);
    ASSERT_EQ(pixels.value.row_pitch, width * 4);
    ASSERT_EQ(pixels.value.data.size(), width * height * 4);
    const text::layout_metrics metrics{text::metrics(label->get())};
    const auto center{static_cast<std::size_t>(metrics.width * 0.5f)};
    const auto middle{static_cast<std::size_t>(metrics.first_baseline - image_size.y * 0.5f)};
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
    const auto font{nori::graphics::text::create_font({font_bytes_, 0})};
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
    nori::graphics::render_encoder* const commands{nori::graphics::begin_encode(pass)};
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
