#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <ranges>
#include <span>

#include <gtest/gtest.h>

#include <nori/asset.hpp>

#include "asset_test_helpers.hpp"

namespace
{
class image_test : public nori_test::asset_test_base
{
protected:
    void SetUp() override
    {
        ASSERT_NO_FATAL_FAILURE(nori_test::asset_test_base::SetUp());
        nori_test::write_bytes(directory_ / "image.png", std::as_bytes(std::span{nori_test::red_png}));
    }

    void write_jpeg(const std::filesystem::path& file) const
    {
        nori_test::write_bytes(file, std::as_bytes(std::span{nori_test::red_jpeg}));
    }
};

TEST_F(image_test, cook_image_preserves_rgba_pixels_without_compression)
{
    const auto image{nori::asset::cook_image(directory_ / "image.png", nori::resource::image_format::rgba8_unorm)};
    ASSERT_TRUE(image);
    EXPECT_EQ(image->format, nori::resource::image_format::rgba8_unorm);
    EXPECT_EQ(image->width, 4u);
    EXPECT_EQ(image->height, 2u);
    EXPECT_EQ(image->mip_levels, 1u);
    ASSERT_EQ(image->data.size(), 32u);
    constexpr std::array pixel{std::byte{255}, std::byte{0}, std::byte{0}, std::byte{128}};
    for (const auto actual : image->data | std::views::chunk(pixel.size()))
    {
        EXPECT_TRUE(std::ranges::equal(actual, pixel));
    }
}

TEST_F(image_test, cook_image_generates_a_mip_chain_for_block_compression)
{
    constexpr std::array formats{
        nori::resource::image_format::bc5_unorm,
        nori::resource::image_format::bc7_unorm,
        nori::resource::image_format::bc7_unorm_srgb
    };
    for (const auto format : formats)
    {
        SCOPED_TRACE(static_cast<unsigned>(format));
        const auto compressed{nori::asset::cook_image(directory_ / "image.png", format, nori::asset::texture_compression_quality::normal)};
        ASSERT_TRUE(compressed);
        EXPECT_EQ(compressed->format, format);
        EXPECT_EQ(compressed->width, 4u);
        EXPECT_EQ(compressed->height, 2u);
        EXPECT_EQ(compressed->mip_levels, 3u);
        EXPECT_EQ(compressed->data.size(), 48u);
    }
}

TEST_F(image_test, cook_image_rejects_a_truncated_png)
{
    const std::filesystem::path file{directory_ / "image.png"};
    std::filesystem::resize_file(file, 33);
    const auto invalid{nori::asset::cook_image(file, nori::resource::image_format::rgba8_unorm)};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::asset::error_code::invalid_format);
}

TEST_F(image_test, cook_image_decodes_jpeg)
{
    const std::filesystem::path file{directory_ / "image.jpg"};
    write_jpeg(file);

    const auto image{nori::asset::cook_image(file, nori::resource::image_format::rgba8_unorm)};
    ASSERT_TRUE(image);
    EXPECT_EQ(image->format, nori::resource::image_format::rgba8_unorm);
    EXPECT_EQ(image->width, 4u);
    EXPECT_EQ(image->height, 2u);
    EXPECT_EQ(image->mip_levels, 1u);
    ASSERT_EQ(image->data.size(), 32u);
    for (const auto pixel : image->data | std::views::chunk(4))
    {
        EXPECT_GE(std::to_integer<unsigned>(pixel[0]), 240u);
        EXPECT_LE(std::to_integer<unsigned>(pixel[1]), 15u);
        EXPECT_LE(std::to_integer<unsigned>(pixel[2]), 15u);
        EXPECT_EQ(std::to_integer<unsigned>(pixel[3]), 255u);
    }
}

TEST_F(image_test, cook_image_rejects_a_truncated_jpeg)
{
    const std::filesystem::path file{directory_ / "image.jpg"};
    write_jpeg(file);
    std::filesystem::resize_file(file, 33);

    const auto invalid{nori::asset::cook_image(file, nori::resource::image_format::rgba8_unorm)};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::asset::error_code::invalid_format);
}
} // namespace
