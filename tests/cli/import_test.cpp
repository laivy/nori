#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>
#include <nori/resource.hpp>

#include "../asset/image_test_data.hpp"
#include "cli_test_helpers.hpp"

namespace
{
void write_text(const std::filesystem::path& path, std::string_view value)
{
    std::ofstream output{path, std::ios::binary};
    output.write(value.data(), static_cast<std::streamsize>(value.size()));
}

class import_test : public cli_test_fixture
{
};

TEST_F(import_test, import_binary)
{
    write_bytes(binary_path_, {0x01, 0x02, 0x03, 0x04});
    const auto imported{call("import", {{"type", "binary"}, {"path", lhs_ + "::data"}, {"source", binary_path_.generic_string()}})};
    ASSERT_TRUE(imported);
    EXPECT_TRUE(imported->is_null());

    const auto value{call("get", {{"path", lhs_ + "::data"}})};
    ASSERT_TRUE(value);
    EXPECT_EQ(value->at("type"), "binary");
    EXPECT_EQ(value->at("size"), 4u);
}

TEST_F(import_test, import_model)
{
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", lhs_ + "::cube"}, {"source", {{"model", NORI_UFBX_CUBE_PATH}}}}));
    ASSERT_TRUE(call("set", {{"path", lhs_ + "::cube/stale"}, {"type", "string"}, {"value", "old"}}));
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", lhs_ + "::cube"}, {"source", {{"model", NORI_UFBX_CUBE_PATH}}}, {"quality", "quick"}}));
    EXPECT_TRUE(nori::resource::find(lhs_ + "::cube/stale"));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());
    const nori::resource::handle root{nori::resource::find(lhs_).value()};
    const nori::resource::handle target{nori::resource::find(root, "cube").value()};
    EXPECT_EQ(nori::resource::type_of(target), nori::resource::property_type::binary);
    const auto decoded{nori::resource::get<nori::resource::model>(lhs_ + "::cube")};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->nodes.size(), 2u);
    ASSERT_EQ(decoded->meshes.size(), 1u);
    EXPECT_FALSE(decoded->nodes[0].parent_index);
    EXPECT_EQ(decoded->nodes[1].parent_index, 0u);
    EXPECT_EQ(decoded->nodes[1].mesh_index, 0u);
    const nori::resource::model::mesh& geometry{decoded->meshes.front()};
    EXPECT_EQ(geometry.indices.size(), 36u);
    EXPECT_EQ(geometry.triangle_material_slots.size(), 12u);
    EXPECT_EQ(geometry.vertices.front().joint_node_indices.front(), std::numeric_limits<std::uint32_t>::max());
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target).value().meshes.front().indices, geometry.indices);
    EXPECT_EQ(nori::resource::get<nori::resource::model>(root, "cube").value().nodes[1].name, decoded->nodes[1].name);
}

TEST_F(import_test, model_query_reports_type_format_and_lookup_errors)
{
    const std::string path{lhs_ + "::cube"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_CUBE_PATH}}}}));
    const nori::resource::handle target{nori::resource::find(path).value()};
    ASSERT_TRUE(nori::resource::load(target));
    const auto manifest{nori::resource::get<nori::resource::binary>(target).value()};
    ASSERT_TRUE(nori::resource::set(target, nori::resource::binary{}));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::type_mismatch});
    nori::resource::binary unsupported{manifest};
    unsupported.data[4] = std::byte{2};
    ASSERT_TRUE(nori::resource::set(target, unsupported));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::invalid_format});
    ASSERT_TRUE(nori::resource::set(target, manifest));
    ASSERT_TRUE(nori::resource::remove(nori::resource::find(path + "/mesh/0").value()));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::not_found});
}

TEST_F(import_test, model_animation_is_named_and_sampled_in_model_node_order)
{
    const std::string path{lhs_ + "::character"};
    const nlohmann::json source{{"model", NORI_UFBX_SKIN_PATH}, {"animation", {{"walk", NORI_UFBX_SKIN_PATH}}}};
    const auto imported{call("import", {{"type", "model"}, {"path", path}, {"source", source}})};
    ASSERT_TRUE(imported);
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());
    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_FALSE(decoded->nodes.empty());
    const std::size_t nodes{decoded->nodes.size()};
    ASSERT_EQ(decoded->animations.size(), 1u);
    const nori::resource::model::animation& clip{decoded->animations.front()};
    EXPECT_EQ(clip.name, "walk");
    ASSERT_GT(clip.frame_count, 1u);
    const std::uint32_t frames{clip.frame_count};
    ASSERT_EQ(clip.local_transforms.size(), static_cast<std::size_t>(frames) * nodes);
    bool changed{false};
    for (std::size_t index{0}; index < nodes; ++index)
    {
        const nori::resource::model::transform& first{clip.local_transforms[index]};
        const nori::resource::model::transform& last{clip.local_transforms[(frames - 1) * nodes + index]};
        changed = changed || first.translation != last.translation || first.rotation != last.rotation || first.scale != last.scale;
    }
    EXPECT_TRUE(changed);

    ASSERT_FALSE(decoded->meshes.empty());
    const nori::resource::model::mesh& geometry{decoded->meshes.front()};
    ASSERT_FALSE(geometry.joints.empty());
    const nori::resource::model::joint& joint{geometry.joints.front()};
    EXPECT_LT(joint.node_index, nodes);

    EXPECT_FLOAT_EQ(joint.inverse_bind_matrix.m44, 1.0f);

    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_SKIN_PATH}}}}));
    EXPECT_FALSE(nori::resource::find(path + "/animation/walk"));
    EXPECT_TRUE(nori::resource::get<nori::resource::model>(path).value().animations.empty());
}

TEST_F(import_test, model_rejects_invalid_animation_sources)
{
    const std::string path{lhs_ + "::character"};
    const auto no_clip{call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_SKIN_PATH}, {"animation", {{"idle", NORI_UFBX_CUBE_PATH}}}}}})};
    ASSERT_FALSE(no_clip);
    EXPECT_EQ(no_clip.error().code, nori::cli::error_code::invalid_format);
    const auto multiple_clips{call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_SKIN_PATH}, {"animation", {{"idle", NORI_UFBX_MULTI_ANIM_PATH}}}}}})};
    ASSERT_FALSE(multiple_clips);
    EXPECT_EQ(multiple_clips.error().code, nori::cli::error_code::invalid_format);
    const auto mismatch{call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_SKIN_PATH}, {"animation", {{"idle", NORI_UFBX_OTHER_SKIN_PATH}}}}}})};
    ASSERT_FALSE(mismatch);
    EXPECT_EQ(mismatch.error().code, nori::cli::error_code::invalid_format);
    const auto invalid_name{call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_UFBX_SKIN_PATH}, {"animation", {{"a::b", NORI_UFBX_SKIN_PATH}}}}}})};
    ASSERT_FALSE(invalid_name);
    EXPECT_EQ(invalid_name.error().code, nori::cli::error_code::invalid_argument);
}

TEST_F(import_test, model_imports_external_textures)
{
    const auto embedded_result{call("import", {{"type", "model"}, {"path", lhs_ + "::embedded"}, {"source", {{"model", NORI_UFBX_TEXTURED_PATH}}}})};
    ASSERT_TRUE(embedded_result);
    EXPECT_TRUE(nori::resource::get<nori::resource::image_view>(lhs_ + "::embedded/texture/0"));
    std::ifstream input{NORI_UFBX_TEXTURED_PATH, std::ios::binary};
    ASSERT_TRUE(input);
    const std::string embedded{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    const std::string external{std::regex_replace(embedded, std::regex{"Content:[[:space:]]*,[[:space:]]*\"[^\"]*\""}, "")};
    ASSERT_NE(external.size(), embedded.size());
    const std::filesystem::path model_path{workdir_ / "model.fbx"};
    write_text(model_path, external);
    const std::filesystem::path texture_dir{workdir_ / "textures"};
    ASSERT_TRUE(std::filesystem::create_directories(texture_dir));
    const std::filesystem::path diffuse{texture_dir / "checkerboard_diffuse.png"};
    const std::filesystem::path emission{texture_dir / "checkerboard_emissive.png"};
    std::filesystem::copy_file(std::filesystem::path{NORI_UFBX_TEXTURE_DIR} / diffuse.filename(), diffuse);
    std::filesystem::copy_file(std::filesystem::path{NORI_UFBX_TEXTURE_DIR} / emission.filename(), emission);
    const std::string target{lhs_ + "::textured"};
    const nlohmann::json params{{"type", "model"}, {"path", target}, {"source", {{"model", model_path.generic_string()}}}};
    const auto imported{call("import", params)};
    ASSERT_TRUE(imported);
    EXPECT_TRUE(nori::resource::get<nori::resource::image_view>(target + "/texture/0"));
    EXPECT_TRUE(nori::resource::get<nori::resource::image_view>(target + "/texture/1"));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());
    const auto decoded{nori::resource::get<nori::resource::model>(target)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->textures.size(), 2u);
    for (std::size_t index{}; index < decoded->textures.size(); ++index)
    {
        const auto child{nori::resource::get<nori::resource::image_view>(target + "/texture/" + std::to_string(index)).value()};
        const nori::resource::image& image{decoded->textures[index]};
        EXPECT_EQ(static_cast<nori::resource::image_view>(image), child);
        EXPECT_NE(image.data.data(), child.data.data());
    }
    ASSERT_FALSE(decoded->materials.empty());
    EXPECT_EQ(decoded->materials.front().base_color_texture_index, 0u);
    EXPECT_EQ(decoded->materials.front().emission_texture_index, 1u);
    std::filesystem::remove(diffuse);
    const auto missing{call("import", params)};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().code, nori::cli::error_code::io_error);
    EXPECT_TRUE(nori::resource::get<nori::resource::image_view>(target + "/texture/0"));

    std::string absolute{external};
    const std::string relative_name{"textures\\checkerboard_diffuse.png"};
    const std::string absolute_name{"C:/other/checkerboard_diffuse.png"};
    for (std::size_t position{}; (position = absolute.find(relative_name, position)) != std::string::npos; position += absolute_name.size())
    {
        absolute.replace(position, relative_name.size(), absolute_name);
    }
    write_text(model_path, absolute);
    const auto invalid_path{call("import", params)};
    ASSERT_FALSE(invalid_path);
    EXPECT_EQ(invalid_path.error().code, nori::cli::error_code::invalid_format);

    const auto texture{nori::resource::find(target + "/texture/0")};
    ASSERT_TRUE(texture);
    ASSERT_TRUE(nori::resource::set(*texture, nori::resource::binary{}));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::type_mismatch});
    ASSERT_TRUE(nori::resource::children_of(nori::resource::parent_of(*texture)));
    ASSERT_TRUE(nori::resource::remove(*texture));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::not_found});
}

TEST_F(import_test, import_image)
{
    std::vector<unsigned char> png(nori_test::red_png.begin(), nori_test::red_png.end());
    write_bytes(image_path_, png);

    ASSERT_TRUE(call("import", {{"type", "image"}, {"path", lhs_ + "::image"}, {"source", image_path_.generic_string()}}));
    const auto image{nori::resource::get<nori::resource::image_view>(lhs_ + "::image").value()};
    EXPECT_EQ(image.format, nori::resource::image_format::rgba8_unorm);
    EXPECT_EQ(image.width, 4u);
    EXPECT_EQ(image.height, 2u);
    EXPECT_EQ(image.mip_levels, 1u);
    ASSERT_EQ(image.data.size(), 32u);
    constexpr std::array pixel{std::byte{255}, std::byte{0}, std::byte{0}, std::byte{128}};
    EXPECT_TRUE(std::equal(pixel.begin(), pixel.end(), image.data.begin()));

    const auto bad_format{call("import", {{"type", "image"}, {"path", lhs_ + "::bad-format"}, {"source", image_path_.generic_string()}, {"format", "bc3"}})};
    ASSERT_FALSE(bad_format);
    EXPECT_EQ(bad_format.error().code, nori::cli::error_code::invalid_argument);

    png.resize(33);
    write_bytes(image_path_, png);
    const auto invalid{call("import", {{"type", "image"}, {"path", lhs_ + "::image"}, {"source", image_path_.generic_string()}})};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::cli::error_code::invalid_format);
    const auto preserved{nori::resource::get<nori::resource::image_view>(lhs_ + "::image").value()};
    ASSERT_EQ(preserved.data.size(), 32u);
    EXPECT_TRUE(std::equal(pixel.begin(), pixel.end(), preserved.data.begin()));
}

TEST_F(import_test, import_shader)
{
    const std::filesystem::path shader_directory{shader_path_.parent_path() / u8"셰이더"};
    ASSERT_TRUE(std::filesystem::create_directory(shader_directory));
    const std::filesystem::path shader_path{shader_directory / shader_path_.filename()};
    write_text(shader_directory / "vertex.hlsli", "float4 transform_vertex(float4 position) { return position; }");
    write_text(shader_path, "#include \"vertex.hlsli\"\nfloat4 main(float4 position : POSITION) : SV_Position { return transform_vertex(position); }");
    ASSERT_TRUE(call("import", {{"type", "shader"}, {"path", lhs_ + "::vertex"}, {"source", nori::core::path_to_utf8(shader_path)}}));
    const auto binary{nori::resource::get<nori::resource::binary_view>(lhs_ + "::vertex").value()};
    ASSERT_GE(binary.data.size(), 4u);
    EXPECT_EQ(std::to_integer<char>(binary.data[0]), 'D');
    EXPECT_EQ(std::to_integer<char>(binary.data[1]), 'X');
    EXPECT_EQ(std::to_integer<char>(binary.data[2]), 'B');
    EXPECT_EQ(std::to_integer<char>(binary.data[3]), 'C');
}

TEST_F(import_test, import_rejects_invalid_shader)
{
    ASSERT_TRUE(call("set", {{"path", lhs_ + "::shader"}, {"type", "string"}, {"value", "preserved"}}));
    write_text(shader_path_, "this is not valid HLSL");
    const auto invalid{call("import", {{"type", "shader"}, {"path", lhs_ + "::shader"}, {"source", shader_path_.generic_string()}})};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::cli::error_code::invalid_format);
    ASSERT_TRUE(invalid.error().data.contains("diagnostics"));
    ASSERT_FALSE(invalid.error().data.at("diagnostics").get_ref<const std::string&>().empty());
    const nlohmann::json response(nlohmann::json::parse(nori::cli::serialize_response(invalid)));
    EXPECT_EQ(response.at("error").at("data").at("diagnostics"), invalid.error().data.at("diagnostics"));
    EXPECT_EQ(nori::resource::get<std::string>(lhs_ + "::shader").value(), "preserved");
}

TEST_F(import_test, import_rejects_invalid_input)
{
    const std::string path{lhs_ + "::preserved"};
    ASSERT_TRUE(call("set", {{"path", path}, {"type", "string"}, {"value", "value"}}));

    const auto unknown_type{call("import", {{"type", "texture"}, {"path", path}, {"source", binary_path_.generic_string()}})};
    ASSERT_FALSE(unknown_type);
    EXPECT_EQ(unknown_type.error().code, nori::cli::error_code::invalid_argument);
    EXPECT_EQ(nori::resource::get<std::string>(path).value(), "value");

    const auto missing_file{call("import", {{"type", "binary"}, {"path", path}, {"source", "does-not-exist.bin"}})};
    ASSERT_FALSE(missing_file);
    EXPECT_EQ(missing_file.error().code, nori::cli::error_code::io_error);
    EXPECT_EQ(nori::resource::get<std::string>(path).value(), "value");

    write_bytes(binary_path_, {0, 1, 2, 3});
    const auto invalid_model{call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", binary_path_.generic_string()}}}})};
    ASSERT_FALSE(invalid_model);
    EXPECT_EQ(invalid_model.error().code, nori::cli::error_code::unsupported_format);
    EXPECT_EQ(nori::resource::get<std::string>(path).value(), "value");
}

TEST_F(import_test, import_preserves_children_on_type_change)
{
    const std::string path{lhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", path}, {"type", "string"}, {"value", "value"}}));
    ASSERT_TRUE(call("set", {{"path", path + "/child"}, {"type", "string"}, {"value", "child"}}));
    write_bytes(binary_path_, {0, 1, 2, 3});

    ASSERT_TRUE(call("import", {{"type", "binary"}, {"path", path}, {"source", binary_path_.generic_string()}}));
    EXPECT_TRUE(call("exists", {{"path", path + "/child"}})->get<bool>());

    ASSERT_TRUE(call("set", {{"path", path + "/keep"}, {"type", "string"}, {"value", "keep"}}));
    ASSERT_TRUE(call("import", {{"type", "binary"}, {"path", path}, {"source", binary_path_.generic_string()}}));
    EXPECT_TRUE(call("exists", {{"path", path + "/keep"}})->get<bool>());
}
} // namespace
