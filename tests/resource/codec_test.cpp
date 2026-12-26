#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include <nori/resource.hpp>

#include "resource_test_helpers.hpp"

namespace
{
class codec_test : public resource_test_base
{
protected:
    nori::resource::result<nori::resource::handle> reopen(const std::filesystem::path& file)
    {
        nori::resource::shutdown();
        if (!nori::resource::initialize(directory_))
        {
            ADD_FAILURE() << "resource initialization failed";
            return std::unexpected{nori::resource::error_code::io_failure};
        }
        return nori::resource::find(nori::resource::path{file});
    }
};

TEST_F(codec_test, empty_document_round_trips_without_children)
{
    const std::filesystem::path file{directory_ / "empty.nori"};
    const std::vector<fixture_property> encoded_properties;
    ASSERT_TRUE(save_fixture(file, encoded_properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    EXPECT_TRUE(children_of_or_fail(*input).empty());
    EXPECT_FALSE(nori::resource::find(*input, "missing"));
}

TEST_F(codec_test, scalar_round_trip_and_float_normalization)
{
    const std::array<fixture_value, 8> cases{nori::resource::empty_t{}, false, true, std::int32_t{-1}, std::numeric_limits<std::int32_t>::min(), std::int64_t{-1}, std::numeric_limits<std::int64_t>::min(), 1.0f};
    const std::filesystem::path file{directory_ / "scalars.nori"};
    std::vector<fixture_property> encoded_properties;
    for (std::size_t index{0}; index < cases.size(); ++index)
    {
        encoded_properties.push_back({0, std::to_string(index), cases[index]});
    }
    ASSERT_TRUE(save_fixture(file, encoded_properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    for (std::uint32_t index{0}; index < cases.size(); ++index)
    {
        const auto value{read_fixture_value(children_of_or_fail(*input)[index])};
        ASSERT_TRUE(value);
        EXPECT_EQ(*value, cases[index]);
    }
    for (const auto [bits, expected] : std::array<std::pair<std::uint32_t, std::uint32_t>, 11>{{
             {0x00000000, 0x00000000},
             {0x80000000, 0x00000000},
             {0x7FC00000, 0x7FC00000},
             {0x7F800001, 0x7FC00000},
             {0xFFC12345, 0x7FC00000},
             {0xFF800001, 0x7FC00000},
             {0x7F800000, 0x7F800000},
             {0xFF800000, 0xFF800000},
             {0x00000001, 0x00000001},
             {0x80000001, 0x80000001},
             {0x3F800000, 0x3F800000},
         }})
    {
        const std::filesystem::path float_file{directory_ / "float.nori"};
        std::vector<fixture_property> float_properties;
        float_properties.push_back({0, "f", std::bit_cast<float>(bits)});
        ASSERT_TRUE(save_fixture(float_file, float_properties));
        const auto loaded{reopen(float_file)};
        ASSERT_TRUE(loaded);
        const auto value{read_fixture_value(children_of_or_fail(*loaded)[0])};
        ASSERT_TRUE(value);
        EXPECT_EQ(std::bit_cast<std::uint32_t>(std::get<float>(*value)), expected);
    }
}

TEST_F(codec_test, topology_round_trip)
{
    const std::array records{
        fixture_property{0, "branch", std::int32_t{10}},
        fixture_property{1, "leaf", std::int32_t{11}},
        fixture_property{1, "nested", std::int32_t{12}},
        fixture_property{2, "inside", std::int32_t{13}},
        fixture_property{0, "other", std::int32_t{14}},
        fixture_property{1, "leaf", std::int32_t{15}},
    };
    const std::filesystem::path file{directory_ / "known.nori"};
    ASSERT_TRUE(save_fixture(file, records));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    const nori::resource::handle root{*input};
    const std::vector<nori::resource::handle> top_level{children_of_or_fail(root)};
    ASSERT_EQ(top_level.size(), 2);
    const std::vector<nori::resource::handle> branch_children{children_of_or_fail(top_level[0])};
    ASSERT_EQ(branch_children.size(), 2);
    const std::vector<nori::resource::handle> nested_children{children_of_or_fail(branch_children[1])};
    ASSERT_EQ(nested_children.size(), 1);
    const std::vector<nori::resource::handle> other_children{children_of_or_fail(top_level[1])};
    ASSERT_EQ(other_children.size(), 1);
    EXPECT_TRUE(children_of_or_fail(branch_children[0]).empty());
    EXPECT_TRUE(children_of_or_fail(nested_children[0]).empty());
    EXPECT_TRUE(children_of_or_fail(other_children[0]).empty());
    const std::array cursors{top_level[0], branch_children[0], branch_children[1], nested_children[0], top_level[1], other_children[0]};
    for (std::size_t index{0}; index < records.size(); ++index)
    {
        EXPECT_EQ(nori::resource::name_of(cursors[index]), records[index].name);
        EXPECT_EQ(nori::resource::type_of(cursors[index]), nori::resource::property_type::int32);
        const auto value{read_fixture_value(cursors[index])};
        ASSERT_TRUE(value);
        ASSERT_TRUE(std::holds_alternative<std::int32_t>(*value));
        EXPECT_EQ(*value, records[index].value);
    }
    const auto other{nori::resource::find(root, "other")};
    ASSERT_TRUE(other);
    EXPECT_EQ(std::get<std::int32_t>(*read_fixture_value(*other)), 14);
    const auto leaf{nori::resource::find(*other, "leaf")};
    ASSERT_TRUE(leaf);
    EXPECT_EQ(std::get<std::int32_t>(*read_fixture_value(*leaf)), 15);
    EXPECT_FALSE(nori::resource::find(root, "missing"));
}

TEST_F(codec_test, child_lookup_is_scoped_to_its_parent)
{
    const std::filesystem::path file{directory_ / "scopes.nori"};
    std::vector<fixture_property> encoded_properties;
    encoded_properties.push_back({0, "first", nori::resource::empty_t{}});
    encoded_properties.push_back({1, "leaf", std::int32_t{1}});
    encoded_properties.push_back({0, "second", nori::resource::empty_t{}});
    encoded_properties.push_back({1, "leaf", std::int32_t{2}});
    ASSERT_TRUE(save_fixture(file, encoded_properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    const nori::resource::handle root{*input};
    const std::vector<nori::resource::handle> children{children_of_or_fail(root)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(children[0]), "first");
    EXPECT_EQ(nori::resource::name_of(children[1]), "second");
    const auto first{nori::resource::find(root, "first")};
    const auto second{nori::resource::find(root, "second")};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    const std::vector<nori::resource::handle> first_children{children_of_or_fail(*first)};
    const std::vector<nori::resource::handle> second_children{children_of_or_fail(*second)};
    ASSERT_EQ(first_children.size(), 1);
    ASSERT_EQ(second_children.size(), 1);
    EXPECT_EQ(nori::resource::name_of(first_children[0]), "leaf");
    EXPECT_EQ(nori::resource::name_of(second_children[0]), "leaf");
    const auto first_leaf{nori::resource::find(*first, "leaf")};
    const auto second_leaf{nori::resource::find(*second, "leaf")};
    ASSERT_TRUE(first_leaf);
    ASSERT_TRUE(second_leaf);
    EXPECT_EQ(std::get<std::int32_t>(*read_fixture_value(*first_leaf)), 1);
    EXPECT_EQ(std::get<std::int32_t>(*read_fixture_value(*second_leaf)), 2);
    EXPECT_FALSE(nori::resource::find(root, "leaf"));
    EXPECT_FALSE(nori::resource::find(*first, "second"));
    EXPECT_FALSE(nori::resource::find(*first, "missing"));
    EXPECT_FALSE(nori::resource::find(*first_leaf, "leaf"));
}

TEST_F(codec_test, repeated_names_round_trip)
{
    const std::filesystem::path file{directory_ / "name-ids.nori"};
    const std::array properties{
        fixture_property{0, "z", nori::resource::empty_t{}},
        fixture_property{1, "hp", std::int32_t{100}},
        fixture_property{0, "a", nori::resource::empty_t{}},
        fixture_property{1, "hp", std::int32_t{80}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*input, "z/hp").value(), 100);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*input, "a/hp").value(), 80);
}

TEST_F(codec_test, name_lookup_uses_name_order_without_reordering_records)
{
    const std::array records{
        fixture_property{0, "zeta", std::int32_t{0}},
        fixture_property{1, "prefix_z", std::int32_t{1}},
        fixture_property{1, "Alpha", std::int32_t{2}},
        fixture_property{1, "prefix", std::int32_t{3}},
        fixture_property{1, "alpha", std::int32_t{4}},
        fixture_property{0, "alpha", std::int32_t{5}},
        fixture_property{1, "zeta", std::int32_t{6}},
    };
    const std::filesystem::path file{directory_ / "name-order.nori"};
    ASSERT_TRUE(save_fixture(file, records));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    const nori::resource::handle root{*input};
    const std::vector<nori::resource::handle> top_level{children_of_or_fail(root)};
    ASSERT_EQ(top_level.size(), 2);
    const std::vector<nori::resource::handle> first_children{children_of_or_fail(top_level[0])};
    ASSERT_EQ(first_children.size(), 4);
    const std::vector<nori::resource::handle> second_children{children_of_or_fail(top_level[1])};
    ASSERT_EQ(second_children.size(), 1);
    const std::array parents{root, top_level[0], top_level[0], top_level[0], top_level[0], root, top_level[1]};
    const std::array cursors{top_level[0], first_children[0], first_children[1], first_children[2], first_children[3], top_level[1], second_children[0]};
    for (std::size_t index{0}; index < records.size(); ++index)
    {
        const auto found{nori::resource::find(parents[index], records[index].name)};
        ASSERT_TRUE(found);
        EXPECT_EQ(nori::resource::name_of(*found), records[index].name);
        EXPECT_EQ(*read_fixture_value(*found), records[index].value);
        EXPECT_EQ(nori::resource::name_of(cursors[index]), records[index].name);
    }
    EXPECT_FALSE(nori::resource::find(top_level[0], "ALPHA"));
    EXPECT_FALSE(nori::resource::find(top_level[0], "prefi"));
    EXPECT_FALSE(nori::resource::find(top_level[0], "prefix_zz"));
    EXPECT_FALSE(nori::resource::find(root, "prefix"));
}

TEST_F(codec_test, repeated_values_round_trip)
{
    const std::vector<fixture_value> values{
        nori::resource::empty_t{},
        true,
        std::int32_t{42},
        std::int64_t{42},
        42.0f,
        std::string{"same"},
        nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}}},
        nori::resource::binary{{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}}},
    };
    const std::filesystem::path file{directory_ / "dedup.nori"};
    std::vector<fixture_property> encoded_properties;
    for (std::size_t index{0}; index < values.size(); ++index)
    {
        encoded_properties.push_back({0, "first" + std::to_string(index), values[index]});
        encoded_properties.push_back({0, "second" + std::to_string(index), values[index]});
    }
    ASSERT_TRUE(save_fixture(file, encoded_properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    const std::vector<nori::resource::handle> children{children_of_or_fail(*input)};
    ASSERT_EQ(children.size(), values.size() * 2);
    for (std::size_t index{0}; index < values.size(); ++index)
    {
        const auto first{read_fixture_value(children[index * 2])};
        const auto second{read_fixture_value(children[index * 2 + 1])};
        ASSERT_TRUE(first && second);
        EXPECT_EQ(*first, values[index]);
        EXPECT_EQ(*second, values[index]);
    }
}

TEST_F(codec_test, equal_bytes_in_different_value_types_round_trip)
{
    const std::filesystem::path file{directory_ / "pool.nori"};
    const std::string text{"\xFF\0x", 3};
    const nori::resource::image image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)};
    const nori::resource::binary image_bytes{{
        std::byte{0},
        std::byte{1},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{1},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{1},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{0},
        std::byte{0},
    }};
    std::vector<fixture_property> encoded_properties;
    encoded_properties.push_back({0, "same", std::string{"same"}});
    encoded_properties.push_back({0, "b", nori::resource::binary{{std::byte{'s'}, std::byte{'a'}, std::byte{'m'}, std::byte{'e'}}}});
    encoded_properties.push_back({0, "i", image});
    encoded_properties.push_back({0, "r", image_bytes});
    encoded_properties.push_back({0, "s", text});
    encoded_properties.push_back({0, "e", std::string{}});
    encoded_properties.push_back({0, "z", nori::resource::binary{}});
    ASSERT_TRUE(save_fixture(file, encoded_properties));
    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    const std::vector<nori::resource::handle> children{children_of_or_fail(*input)};
    ASSERT_EQ(children.size(), encoded_properties.size());
    for (std::size_t index{0}; index < children.size(); ++index)
    {
        const auto value{read_fixture_value(children[index])};
        ASSERT_TRUE(value);
        EXPECT_EQ(*value, encoded_properties[index].value);
    }
}

TEST_F(codec_test, image_formats_round_trip)
{
    constexpr std::array formats{nori::resource::image_format::rgba8_unorm, nori::resource::image_format::bc5_unorm, nori::resource::image_format::bc7_unorm, nori::resource::image_format::bc7_unorm_srgb};
    const std::filesystem::path file{directory_ / "image.nori"};
    for (std::size_t index{0}; index < formats.size(); ++index)
    {
        const nori::resource::image image{formats[index], 4, 4, 1, std::vector<std::byte>(index == 0 ? 64 : 16)};
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "image", image});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
        const auto input{reopen(file)};
        ASSERT_TRUE(input);
        const auto value{read_fixture_value(children_of_or_fail(*input)[0])};
        ASSERT_TRUE(value);
        EXPECT_EQ(std::get<nori::resource::image>(*value), image);
    }
}

TEST_F(codec_test, image_mip_lengths_round_trip)
{
    struct image_case
    {
        nori::resource::image_format format;
        std::uint32_t width;
        std::uint32_t height;
        std::uint32_t levels;
        std::size_t bytes;
    };

    const std::filesystem::path file{directory_ / "mips.nori"};
    for (const auto& valid : std::array{
             image_case{nori::resource::image_format::rgba8_unorm, 1, 1, 1, 4},
             image_case{nori::resource::image_format::rgba8_unorm, 2, 2, 2, 20},
             image_case{nori::resource::image_format::rgba8_unorm, 4, 4, 3, 84},
             image_case{nori::resource::image_format::rgba8_unorm, 5, 7, 3, 168},
             image_case{nori::resource::image_format::rgba8_unorm, 1, 8, 4, 60},
             image_case{nori::resource::image_format::bc5_unorm, 1, 1, 1, 16},
             image_case{nori::resource::image_format::bc5_unorm, 2, 2, 2, 32},
             image_case{nori::resource::image_format::bc7_unorm, 4, 4, 3, 48},
             image_case{nori::resource::image_format::bc7_unorm, 5, 7, 3, 96},
             image_case{nori::resource::image_format::bc7_unorm_srgb, 8, 8, 4, 112},
         })
    {
        const nori::resource::image image{valid.format, valid.width, valid.height, valid.levels, std::vector<std::byte>(valid.bytes)};
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "i", image});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
        const auto input{reopen(file)};
        ASSERT_TRUE(input);
        const auto read{read_fixture_value(children_of_or_fail(*input)[0])};
        ASSERT_TRUE(read);
        EXPECT_EQ(std::get<nori::resource::image>(*read), image);
    }
}

TEST_F(codec_test, incomplete_file_reads_report_io_failure)
{
    const std::filesystem::path file{directory_ / "short-read.nori"};
    const std::array properties{fixture_property{0, "value", std::int32_t{42}}};
    for (const bool empty : {true, false})
    {
        ASSERT_TRUE(save_fixture(file, properties));
        std::filesystem::resize_file(file, empty ? 0 : std::filesystem::file_size(file) - 1);
        const auto root{reopen(file)};
        ASSERT_FALSE(root);
        EXPECT_EQ(root.error(), nori::resource::error_code::io_failure);
    }
}

TEST_F(codec_test, incomplete_image_header_and_pixels_report_io_failure)
{
    const std::filesystem::path file{directory_ / "short-image.nori"};
    const std::array properties{
        fixture_property{0, "icon", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}},
    };
    for (const auto removed : {5u, 1u})
    {
        ASSERT_TRUE(save_fixture(file, properties));
        std::filesystem::resize_file(file, std::filesystem::file_size(file) - removed);
        const auto root{reopen(file)};
        ASSERT_TRUE(root);
        const auto res{nori::resource::get<nori::resource::image_view>(*root, "icon")};
        ASSERT_FALSE(res);
        EXPECT_EQ(res.error(), nori::resource::error_code::io_failure);
    }
}

TEST_F(codec_test, name_length_limit_applies_only_when_saving_serialized_names)
{
    const std::filesystem::path file{directory_ / "long-name.nori"};
    const std::string name(65535, 'n');
    const std::string oversized(65536, 'n');
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(root, name, std::int32_t{42}).value()};
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(root, file));
    const std::vector<char> before{file_bytes(file)};
    ASSERT_TRUE(nori::resource::rename(child, oversized));
    const auto failed{nori::resource::save(root)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::invalid_format);
    EXPECT_EQ(nori::resource::name_of(child), oversized);
    EXPECT_EQ(file_bytes(file), before);
    ASSERT_TRUE(nori::resource::rename(child, name));
    const std::string payload(65536, 'v');
    ASSERT_TRUE(nori::resource::set(child, payload));
    ASSERT_TRUE(nori::resource::save(root));
    const auto loaded{reopen(file)};
    ASSERT_TRUE(loaded);
    EXPECT_EQ(nori::resource::get<std::string>(*loaded, name).value(), payload);
    for (const auto& entry : std::filesystem::directory_iterator{directory_})
    {
        EXPECT_NE(entry.path().extension(), ".tmp");
    }
}

TEST_F(codec_test, invalid_name_writes_preserve_destination)
{
    const std::filesystem::path file{directory_ / "name-validation.nori"};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "value", std::int32_t{42}}}));
    const std::vector<char> before{file_bytes(file)};
    for (const auto name : std::array{
             std::string_view{},
             std::string_view{"."},
             std::string_view{".."},
             std::string_view{"bad/name"},
             std::string_view{"bad::name"},
             std::string_view{"bad\0name", 8},
             std::string_view{"bad.nori"},
         })
    {
        const std::array properties{
            fixture_property{0, "valid", std::int32_t{1}},
            fixture_property{0, std::string{name}, std::int32_t{2}},
        };
        const auto failed{save_fixture(file, properties)};
        ASSERT_FALSE(failed);
        EXPECT_EQ(failed.error(), nori::resource::error_code::invalid_format);
        EXPECT_EQ(file_bytes(file), before);
    }
    for (const auto& entry : std::filesystem::directory_iterator{directory_})
    {
        EXPECT_NE(entry.path().extension(), ".tmp");
    }
}

TEST_F(codec_test, invalid_image_writes_preserve_destination)
{
    const std::filesystem::path file{directory_ / "image-validation.nori"};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "value", std::int32_t{42}}}));
    const std::vector<char> before{file_bytes(file)};
    for (const auto& invalid : std::array{
             nori::resource::image{nori::resource::image_format::rgba8_unorm, 0, 1, 1, {}},
             nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 0, 1, {}},
             nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 0, {}},
             nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 2, std::vector<std::byte>(8)},
             nori::resource::image{nori::resource::image_format::rgba8_unorm, UINT32_MAX, UINT32_MAX, 32, {}},
             nori::resource::image{nori::resource::image_format::bc7_unorm, 8, 8, 4, std::vector<std::byte>(111)},
             nori::resource::image{nori::resource::image_format::bc7_unorm, 8, 8, 4, std::vector<std::byte>(113)},
             nori::resource::image{nori::resource::image_format{255}, 1, 1, 1, std::vector<std::byte>(4)},
         })
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "image", invalid});
        const auto failed{save_fixture(file, encoded_properties)};
        ASSERT_FALSE(failed);
        EXPECT_EQ(failed.error(), nori::resource::error_code::invalid_format);
        EXPECT_EQ(file_bytes(file), before);
    }
}

TEST_F(codec_test, compressible_payloads_round_trip_and_shrink_file)
{
    const std::string text(4096, 'a');
    const nori::resource::binary payload{std::vector<std::byte>(4096, std::byte{0x2A})};
    const nori::resource::image rgba_image{nori::resource::image_format::rgba8_unorm, 64, 64, 1, std::vector<std::byte>(64 * 64 * 4, std::byte{0x7F})};
    const nori::resource::image bc7_image{nori::resource::image_format::bc7_unorm, 64, 64, 1, std::vector<std::byte>(16 * 16 * 16, std::byte{0x11})};
    const std::size_t raw_total{text.size() + payload.data.size() + rgba_image.data.size() + bc7_image.data.size()};
    const std::array properties{
        fixture_property{0, "text", text},
        fixture_property{0, "payload", payload},
        fixture_property{0, "rgba", rgba_image},
        fixture_property{0, "bc7", bc7_image},
    };
    const std::filesystem::path file{directory_ / "compressed.nori"};
    ASSERT_TRUE(save_fixture(file, properties));
    EXPECT_LT(std::filesystem::file_size(file), raw_total / 4);

    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    EXPECT_EQ(nori::resource::get<std::string>(*input, "text").value(), text);
    EXPECT_EQ(nori::resource::get<nori::resource::binary>(*input, "payload").value(), payload);
    EXPECT_EQ(nori::resource::get<nori::resource::image>(*input, "rgba").value(), rgba_image);
    EXPECT_EQ(nori::resource::get<nori::resource::image>(*input, "bc7").value(), bc7_image);
}

TEST_F(codec_test, incompressible_and_small_payloads_fall_back_without_inflation)
{
    std::mt19937 rng{12345u};
    std::vector<std::byte> random_bytes(4096);
    for (auto& byte : random_bytes)
    {
        byte = std::byte{static_cast<unsigned char>(rng() & 0xFFu)};
    }
    const nori::resource::binary incompressible{random_bytes};
    const std::string small_text{"hello"};
    const nori::resource::binary small_binary{std::vector<std::byte>(64, std::byte{0x01})};
    const std::array properties{
        fixture_property{0, "random", incompressible},
        fixture_property{0, "small_text", small_text},
        fixture_property{0, "small_bin", small_binary},
    };
    const std::filesystem::path file{directory_ / "fallback.nori"};
    ASSERT_TRUE(save_fixture(file, properties));
    const std::uintmax_t raw_total{incompressible.data.size() + small_text.size() + small_binary.data.size()};
    // 헤더 및 테이블 메타데이터 오버헤드만 허용
    EXPECT_LT(std::filesystem::file_size(file), raw_total + 256);

    const auto input{reopen(file)};
    ASSERT_TRUE(input);
    EXPECT_EQ(nori::resource::get<nori::resource::binary>(*input, "random").value(), incompressible);
    EXPECT_EQ(nori::resource::get<std::string>(*input, "small_text").value(), small_text);
    EXPECT_EQ(nori::resource::get<nori::resource::binary>(*input, "small_bin").value(), small_binary);
}

TEST_F(codec_test, compressed_image_rejects_pixel_count_mismatch_in_plain_header)
{
    const nori::resource::image picture{nori::resource::image_format::rgba8_unorm, 64, 64, 1, std::vector<std::byte>(64 * 64 * 4)};
    const std::filesystem::path file{directory_ / "image-header.nori"};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "image", picture}}));
    ASSERT_LT(std::filesystem::file_size(file), picture.data.size());

    std::uint64_t offset{0};
    {
        std::ifstream input{file, std::ios::binary};
        input.seekg(40);
        offset = read_value<std::uint64_t>(input);
        input.seekg(static_cast<std::streamoff>(offset));
        ASSERT_EQ(read_value<std::uint8_t>(input), std::to_underlying(picture.format));
        ASSERT_EQ(read_value<std::uint32_t>(input), picture.width);
        ASSERT_EQ(read_value<std::uint32_t>(input), picture.height);
        ASSERT_EQ(read_value<std::uint32_t>(input), picture.mip_levels);
    }
    {
        std::fstream stream{file, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekp(static_cast<std::streamoff>(offset + 1));
        ASSERT_TRUE(stream.put(32));
    }

    const auto root{reopen(file)};
    ASSERT_TRUE(root);
    const auto res{nori::resource::get<nori::resource::image>(*root, "image")};
    ASSERT_FALSE(res);
    EXPECT_EQ(res.error(), nori::resource::error_code::invalid_format);
}

TEST_F(codec_test, duplicate_compressed_payloads_deduplicate_in_data_pool)
{
    const nori::resource::binary payload{std::vector<std::byte>(8192, std::byte{0x55})};
    const std::filesystem::path single_file{directory_ / "single.nori"};
    const std::filesystem::path double_file{directory_ / "double.nori"};
    ASSERT_TRUE(save_fixture(single_file, std::array{fixture_property{0, "first", payload}}));
    ASSERT_TRUE(save_fixture(double_file, std::array{
                                              fixture_property{0, "first", payload},
                                              fixture_property{0, "second", payload},
                                          }));
    const std::uintmax_t single_size{std::filesystem::file_size(single_file)};
    const std::uintmax_t double_size{std::filesystem::file_size(double_file)};
    // 추가 프로퍼티 엔트리(28B)와 이름 테이블 엔트리(8B)만 증가
    EXPECT_LE(double_size, single_size + 64);

    const auto input{reopen(double_file)};
    ASSERT_TRUE(input);
    EXPECT_EQ(nori::resource::get<nori::resource::binary>(*input, "first").value(), payload);
    EXPECT_EQ(nori::resource::get<nori::resource::binary>(*input, "second").value(), payload);
}

TEST_F(codec_test, corrupted_or_truncated_compressed_payload_reports_error)
{
    const std::filesystem::path file{directory_ / "corrupt-compressed.nori"};
    const nori::resource::binary payload{std::vector<std::byte>(4096, std::byte{0x33})};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "blob", payload}}));
    ASSERT_LT(std::filesystem::file_size(file), payload.data.size() / 2);

    std::uint64_t data_pool_offset{0};
    {
        std::ifstream input{file, std::ios::binary};
        input.seekg(40);
        data_pool_offset = read_value<std::uint64_t>(input);
    }
    {
        std::fstream stream{file, std::ios::binary | std::ios::in | std::ios::out};
        stream.seekg(static_cast<std::streamoff>(data_pool_offset));
        const char original{static_cast<char>(stream.get())};
        stream.seekp(static_cast<std::streamoff>(data_pool_offset));
        stream.put(static_cast<char>(original ^ 0xFF));
    }
    {
        const auto root{reopen(file)};
        ASSERT_TRUE(root);
        const auto res{nori::resource::get<nori::resource::binary>(*root, "blob")};
        ASSERT_FALSE(res);
        EXPECT_EQ(res.error(), nori::resource::error_code::invalid_format);
    }

    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "blob", payload}}));
    std::filesystem::resize_file(file, std::filesystem::file_size(file) - 1);
    {
        const auto root{reopen(file)};
        ASSERT_TRUE(root);
        const auto res{nori::resource::get<nori::resource::binary>(*root, "blob")};
        ASSERT_FALSE(res);
        EXPECT_EQ(res.error(), nori::resource::error_code::io_failure);
    }
}

TEST_F(codec_test, audio_pcm_and_compressed_round_trip)
{
    const nori::resource::audio pcm_clip{
        .format = nori::resource::audio_format::pcm_s16,
        .sample_rate = 48000,
        .channels = 2,
        .frame_count = 512,
        .data = std::vector<std::byte>(512u * 2u * 2u, std::byte{0x12})
    };
    const nori::resource::audio mp3_clip{
        .format = nori::resource::audio_format::mp3,
        .sample_rate = 44100,
        .channels = 1,
        .frame_count = 1152,
        .data = std::vector<std::byte>(128, std::byte{0x34})
    };
    const std::filesystem::path file{directory_ / "audio.nori"};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "pcm", pcm_clip}, fixture_property{0, "mp3", mp3_clip}}));
    const auto root{reopen(file)};
    ASSERT_TRUE(root);
    EXPECT_EQ(nori::resource::type_of(nori::resource::find(*root, "pcm").value()), nori::resource::property_type::audio);
    EXPECT_EQ(nori::resource::type_of(nori::resource::find(*root, "mp3").value()), nori::resource::property_type::audio);
    EXPECT_EQ(nori::resource::get<nori::resource::audio>(*root, "pcm").value(), pcm_clip);
    EXPECT_EQ(nori::resource::get<nori::resource::audio>(*root, "mp3").value(), mp3_clip);
}
} // namespace
