#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>
#include <nori/resource.hpp>

#include "resource_test_helpers.hpp"

namespace
{
class lifecycle_test : public testing::Test
{
protected:
    void TearDown() override
    {
        nori::resource::shutdown();
    }
};

TEST_F(lifecycle_test, resource_creation_works_after_reinitialization)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-reinitialization"};
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::handle old_handle{create_resource("old.nori")};
    const nori::resource::handle old_child{create_resource("old.nori::child")};
    ASSERT_TRUE(old_handle);
    ASSERT_TRUE(old_child);
    nori::resource::shutdown();

    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::handle new_document{nori::resource::create_root()};
    EXPECT_TRUE(children_of_or_fail(new_document).empty());
}

TEST_F(lifecycle_test, initialize_can_retry_after_invalid_directory)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-initialization-failure"};
    const std::filesystem::path unresolvable{workdir.path() / std::string(40000, 'a')};
    EXPECT_FALSE(nori::resource::initialize(unresolvable));
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::handle document{nori::resource::create_root()};
    EXPECT_TRUE(children_of_or_fail(document).empty());
}

TEST_F(lifecycle_test, reinitializing_discards_unsaved_state)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-lifecycle-contract"};
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::handle old_child{create_resource("old.nori::child")};
    ASSERT_TRUE(old_child);
    EXPECT_EQ(nori::resource::find("old.nori::child"), old_child);

    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const auto missing{nori::resource::find("old.nori::child")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);
}

TEST_F(lifecycle_test, shutdown_can_be_called_twice_before_initializing_again)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-repeated-shutdown"};
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    nori::resource::shutdown();
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::handle document{nori::resource::create_root()};
    ASSERT_TRUE(document);
    EXPECT_TRUE(children_of_or_fail(document).empty());
}

TEST_F(lifecycle_test, scalars_and_cached_values_round_trip_across_reopen)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-round-trip"};
    const std::filesystem::path& directory{workdir.path()};
    const std::filesystem::path file{directory / "round-trip.nori"};
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle value{create_resource(root_path + "::message")};
        const nori::resource::handle yes{create_resource(root_path + "::yes")};
        const nori::resource::handle no{create_resource(root_path + "::no")};
        ASSERT_TRUE(nori::resource::set(value, std::string{"hello"}));
        ASSERT_TRUE(nori::resource::set(yes, true));
        ASSERT_TRUE(nori::resource::set(no, false));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::handle value{nori::resource::find(root_path + "::message").value()};
        ASSERT_TRUE(value);
        EXPECT_EQ(nori::resource::get<std::string>(value).value(), "hello");
        EXPECT_TRUE(nori::resource::get<bool>(root_path + "::yes").value());
        EXPECT_FALSE(nori::resource::get<bool>(root_path + "::no").value());
        const auto missing{nori::resource::find(root_path + "::missing")};
        ASSERT_FALSE(missing);
        EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);
        ASSERT_TRUE(std::filesystem::remove(file));
        const auto cached{nori::resource::find(root_path + "::message")};
        ASSERT_TRUE(cached);
        EXPECT_EQ(*cached, value);
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, unicode_paths_and_values_round_trip_across_reopen)
{
    const scoped_temp_dir workdir{
        std::filesystem::temp_directory_path() /
        nori::core::utf8_to_path("nori-한글-😀")
    };
    const std::filesystem::path& directory{workdir.path()};
    const std::filesystem::path file{
        directory / nori::core::utf8_to_path("자료-e\u0301.nori")
    };
    const std::string root_path{nori::core::path_to_utf8(file)};
    const std::string value_path{root_path + "::한글/메시지😀"};
    constexpr std::string_view expected{"안녕하세요 e\u0301 😀"};
    {
        ASSERT_TRUE(nori::resource::initialize());
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle value{create_resource(value_path)};
        ASSERT_TRUE(nori::resource::set(value, std::string{expected}));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const auto value{nori::resource::get<std::string>(value_path)};
        ASSERT_TRUE(value);
        EXPECT_EQ(*value, expected);
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, binary_payloads_round_trip_across_reopen)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-binary-round-trip"};
    const std::filesystem::path& directory{workdir.path()};
    const std::filesystem::path file{directory / "shaders.nori"};
    const std::array bytes{
        std::byte{0x44}, std::byte{0x58}, std::byte{0x49}, std::byte{0x4C}, std::byte{0x00}, std::byte{0x7F}, std::byte{0x80}, std::byte{0xFF}, std::byte{0x00}, std::byte{0x10}, std::byte{0x20}
    };
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle shader{create_resource(root_path + "::vertex")};
        const nori::resource::handle empty{create_resource(root_path + "::empty")};
        ASSERT_TRUE(nori::resource::set(shader, nori::resource::binary{.data = {bytes.begin(), bytes.end()}}));
        ASSERT_TRUE(nori::resource::set(empty, nori::resource::binary{}));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::binary_view shader{
            nori::resource::get<nori::resource::binary_view>(root_path + "::vertex").value()
        };
        EXPECT_TRUE(std::ranges::equal(shader.data, bytes));
        EXPECT_TRUE(nori::resource::get<nori::resource::binary_view>(root_path + "::empty").value().data.empty());
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, image_metadata_and_pixels_round_trip_across_reopen)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-image-round-trip"};
    const std::filesystem::path& directory{workdir.path()};
    const std::filesystem::path file{directory / "image.nori"};
    const std::array pixels{
        std::byte{0x10}, std::byte{0x20}, std::byte{0x30}, std::byte{0x40}, std::byte{0x50}, std::byte{0x60}, std::byte{0x70}, std::byte{0x80}
    };
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle value{create_resource(root_path + "::pixels")};
        const nori::resource::image asset{
            .width = 2,
            .height = 1,
            .mip_levels = 1,
            .data = {pixels.begin(), pixels.end()}
        };
        ASSERT_TRUE(nori::resource::set(value, asset));

        const nori::resource::image_view first{nori::resource::get<nori::resource::image_view>(value).value()};
        const nori::resource::image_view second{nori::resource::get<nori::resource::image_view>(value).value()};
        EXPECT_EQ(first.data.data(), second.data.data());
        EXPECT_TRUE(std::ranges::equal(first.data, pixels));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const nori::resource::handle value{
            nori::resource::find(nori::core::path_to_utf8(file) + "::pixels").value()
        };
        ASSERT_TRUE(value);
        const nori::resource::image_view image{nori::resource::get<nori::resource::image_view>(value).value()};
        EXPECT_EQ(image.format, nori::resource::image_format::rgba8_unorm);
        EXPECT_EQ(image.width, 2);
        EXPECT_EQ(image.height, 1);
        EXPECT_EQ(image.mip_levels, 1);
        EXPECT_TRUE(std::ranges::equal(image.data, pixels));
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, compressed_image_format_and_mips_round_trip_across_reopen)
{
    const scoped_temp_dir workdir{
        std::filesystem::temp_directory_path() / "nori-bc-image-round-trip"
    };
    const std::filesystem::path& directory{workdir.path()};
    const std::filesystem::path file{directory / "image.nori"};
    const std::vector<std::byte> blocks{112, std::byte{0x5A}};
    {
        ASSERT_TRUE(nori::resource::initialize());
        const std::string root_path{nori::core::path_to_utf8(file)};
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle value{create_resource(root_path + "::texture")};
        ASSERT_TRUE(nori::resource::set(value, nori::resource::image{.format = nori::resource::image_format::bc7_unorm_srgb, .width = 8, .height = 8, .mip_levels = 4, .data = blocks}));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const auto image{nori::resource::get<nori::resource::image_view>(
            nori::core::path_to_utf8(file) + "::texture"
        )
                .value()};
        EXPECT_EQ(image.format, nori::resource::image_format::bc7_unorm_srgb);
        EXPECT_EQ(image.width, 8u);
        EXPECT_EQ(image.height, 8u);
        EXPECT_EQ(image.mip_levels, 4u);
        EXPECT_TRUE(std::ranges::equal(image.data, blocks));
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, document_in_dotted_directory_round_trips)
{
    const scoped_temp_dir workdir{
        std::filesystem::temp_directory_path() / "nori-file-boundary-round-trip"
    };
    const std::filesystem::path& base{workdir.path()};
    const std::filesystem::path directory{base / "directory.nori"};
    const std::filesystem::path file{directory / "test.nori"};
    const std::string root_path{nori::core::path_to_utf8(file)};
    const std::string value_path{root_path + "::hello.value/deep.value"};
    std::filesystem::create_directories(directory);
    {
        ASSERT_TRUE(nori::resource::initialize());
        const nori::resource::handle root{create_resource(root_path)};
        const nori::resource::handle value{create_resource(value_path)};
        ASSERT_TRUE(nori::resource::set(value, std::string{"boundary"}));
        ASSERT_TRUE(nori::resource::save_as(root, file));
        nori::resource::shutdown();
    }
    {
        ASSERT_TRUE(nori::resource::initialize());
        const auto value{nori::resource::get<std::string>(value_path)};
        ASSERT_TRUE(value);
        EXPECT_EQ(*value, "boundary");
        nori::resource::shutdown();
    }
}

TEST_F(lifecycle_test, owning_values_survive_shutdown)
{
    const scoped_temp_dir workdir{std::filesystem::temp_directory_path() / "nori-resource-value-lifetime"};
    ASSERT_TRUE(nori::resource::initialize(workdir.path()));
    const nori::resource::image expected_image{
        .width = 1,
        .height = 1,
        .mip_levels = 1,
        .data = {std::byte{0x01}, std::byte{0x02}, std::byte{0x03}, std::byte{0x04}}
    };
    const nori::resource::binary expected_binary{
        .data = {std::byte{0x05}, std::byte{0x06}, std::byte{0x07}}
    };
    const nori::resource::handle image{create_resource("owning-shutdown.nori::image")};
    const nori::resource::handle binary{create_resource("owning-shutdown.nori::binary")};
    ASSERT_TRUE(nori::resource::set(image, expected_image));
    ASSERT_TRUE(nori::resource::set(binary, expected_binary));

    const nori::resource::image image_copy{nori::resource::get<nori::resource::image>(image).value()};
    const nori::resource::binary binary_copy{nori::resource::get<nori::resource::binary>(binary).value()};
    nori::resource::shutdown();

    EXPECT_EQ(image_copy, expected_image);
    EXPECT_EQ(binary_copy, expected_binary);
}

TEST_F(lifecycle_test, absolute_path_of_uses_the_initialized_resource_root)
{
    ASSERT_TRUE(nori::resource::initialize());
    const nori::resource::result<nori::resource::path> from_cwd{nori::resource::absolute_path_of("document.nori")};
    ASSERT_TRUE(from_cwd);
    EXPECT_EQ(*from_cwd, bound_resource_path(std::filesystem::current_path() / "document.nori"));

    const scoped_temp_dir custom_dir{std::filesystem::temp_directory_path() / "nori-resource-absolute-path"};
    const std::filesystem::path root{custom_dir.path() / "root"};
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    ASSERT_FALSE(ec);
    ASSERT_TRUE(nori::resource::initialize(custom_dir.path() / "sub" / ".." / "root"));

    const std::filesystem::path missing_file{root / "missing/document.nori"};
    ASSERT_FALSE(std::filesystem::exists(missing_file));
    const nori::resource::result<nori::resource::path> from_custom_root{
        nori::resource::absolute_path_of("unused/../missing/document.nori")
    };
    ASSERT_TRUE(from_custom_root);
    EXPECT_EQ(*from_custom_root, bound_resource_path(missing_file));
}
} // namespace
