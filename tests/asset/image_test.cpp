#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include <nori/asset.hpp>

#include "../resource/resource_test_helpers.hpp"
#include "image_test_data.hpp"

namespace
{
class image_test : public resource_test
{
};

TEST_F(image_test, cook_image_formats)
{
    const auto file{directory_ / "image.png"};
    {
        std::ofstream output{file, std::ios::binary};
        output.write(reinterpret_cast<const char*>(nori_test::red_png.data()), static_cast<std::streamsize>(nori_test::red_png.size()));
        ASSERT_TRUE(output);
    }

    const auto image{nori::asset::cook_image(file, nori::resource::image_format::rgba8_unorm)};
    ASSERT_TRUE(image);
    EXPECT_EQ(image->format, nori::resource::image_format::rgba8_unorm);
    EXPECT_EQ(image->width, 4u);
    EXPECT_EQ(image->height, 2u);
    EXPECT_EQ(image->mip_levels, 1u);
    ASSERT_EQ(image->data.size(), 32u);
    constexpr std::array pixel{std::byte{255}, std::byte{0}, std::byte{0}, std::byte{128}};
    for (std::size_t offset{0}; offset < image->data.size(); offset += pixel.size())
    {
        EXPECT_TRUE(std::equal(pixel.begin(), pixel.end(), image->data.begin() + offset));
    }

    constexpr std::array formats{
        nori::resource::image_format::bc5_unorm,
        nori::resource::image_format::bc7_unorm,
        nori::resource::image_format::bc7_unorm_srgb
    };
    for (const auto format : formats)
    {
        const auto compressed{nori::asset::cook_image(file, format, nori::asset::texture_compression_quality::normal)};
        ASSERT_TRUE(compressed);
        EXPECT_EQ(compressed->format, format);
        EXPECT_EQ(compressed->width, 4u);
        EXPECT_EQ(compressed->height, 2u);
        EXPECT_EQ(compressed->mip_levels, 3u);
        EXPECT_EQ(compressed->data.size(), 48u);
    }

    std::filesystem::resize_file(file, 33);
    const auto invalid{nori::asset::cook_image(file, nori::resource::image_format::rgba8_unorm)};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::asset::error_code::invalid_format);
}
}
