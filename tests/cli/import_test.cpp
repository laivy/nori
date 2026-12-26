#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>
#include <nori/resource.hpp>

#include "../asset/asset_test_helpers.hpp"
#include "../asset/audio_test_helpers.hpp"
#include "cli_test_helpers.hpp"

namespace
{
void write_text(const std::filesystem::path& path, std::string_view value)
{
    std::ofstream output{path, std::ios::binary};
    output.write(value.data(), static_cast<std::streamsize>(value.size()));
}

std::filesystem::path write_textured_gltf(const std::filesystem::path& workdir)
{
    const std::filesystem::path source{workdir / "textured.gltf"};
    write_text(source, R"({
        "asset":{"version":"2.0"},
        "images":[{"uri":"red%20pixel.png"},{"uri":"red%20pixel.png"}],
        "textures":[{"source":0},{"source":1}],
        "materials":[{"pbrMetallicRoughness":{"metallicFactor":0.25,"roughnessFactor":0.75,"baseColorTexture":{"index":0},"metallicRoughnessTexture":{"index":0}},
                      "occlusionTexture":{"index":1,"strength":0.5},"normalTexture":{"index":0,"scale":0.125},"emissiveFactor":[0,1,0]}]
    })");
    write_bytes(workdir / "red pixel.png", std::vector<unsigned char>{nori_test::red_png.begin(), nori_test::red_png.end()});
    return source;
}

class import_test : public cli_test_fixture
{
};

TEST_F(import_test, import_binary_stores_payload)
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

TEST_F(import_test, import_model_decodes_structure)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());

    const nori::resource::handle target{nori::resource::find(path).value()};
    EXPECT_EQ(nori::resource::type_of(target), nori::resource::property_type::binary);
    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->nodes.size(), 2u);
    ASSERT_EQ(decoded->meshes.size(), 1u);
    EXPECT_FALSE(decoded->nodes[0].parent_index);
    EXPECT_EQ(decoded->nodes[1].parent_index, 0u);
    EXPECT_EQ(decoded->nodes[1].mesh_index, 0u);
    const nori::resource::model::mesh& geometry{decoded->meshes.front()};
    EXPECT_EQ(geometry.indices.size(), 3u);
    EXPECT_EQ(geometry.primitives.size(), 1u);
    EXPECT_EQ(geometry.vertices.front().joint_indices.front(), 0u);
}

TEST_F(import_test, model_lookup_resolves_imported_model_by_handle_and_name)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());

    const nori::resource::handle root{nori::resource::find(lhs_).value()};
    const nori::resource::handle target{nori::resource::find(root, "triangle").value()};
    const auto expected{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(expected);
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target).value().meshes.front().indices, expected->meshes.front().indices);
    EXPECT_EQ(nori::resource::get<nori::resource::model>(root, "triangle").value().nodes[1].name, expected->nodes[1].name);
}

TEST_F(import_test, import_model_preserves_existing_children)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    ASSERT_TRUE(call("set", {{"path", path + "/stale"}, {"type", "string"}, {"value", "old"}}));
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}, {"quality", "quick"}}));
    EXPECT_TRUE(nori::resource::find(path + "/stale"));
}

TEST_F(import_test, model_query_rejects_empty_manifest)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const nori::resource::handle target{nori::resource::find(path).value()};
    ASSERT_TRUE(nori::resource::set(target, nori::resource::binary{}));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::invalid_format});
}

TEST_F(import_test, model_query_rejects_unsupported_manifest_version)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const nori::resource::handle target{nori::resource::find(path).value()};
    nori::resource::binary manifest{nori::resource::get<nori::resource::binary>(target).value()};
    manifest.data[0] = std::byte{2};
    ASSERT_TRUE(nori::resource::set(target, manifest));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::invalid_format});
}

TEST_F(import_test, model_query_rejects_truncated_mesh_data)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const nori::resource::handle target{nori::resource::find(path).value()};
    const nori::resource::handle mesh{nori::resource::find(path + "/mesh/0").value()};
    nori::resource::binary truncated{nori::resource::get<nori::resource::binary>(mesh).value()};
    truncated.data.pop_back();
    ASSERT_TRUE(nori::resource::set(mesh, truncated));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::invalid_format});
}

TEST_F(import_test, model_query_rejects_missing_mesh)
{
    const std::string path{lhs_ + "::triangle"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const nori::resource::handle target{nori::resource::find(path).value()};
    const nori::resource::handle mesh{nori::resource::find(path + "/mesh/0").value()};
    ASSERT_TRUE(nori::resource::remove(mesh));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(target), std::unexpected{nori::resource::error_code::not_found});
}

TEST_F(import_test, import_model_imports_animation_clip)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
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
    ASSERT_EQ(frames, 31u);
    ASSERT_EQ(clip.local_transforms.size(), static_cast<std::size_t>(frames) * nodes);
    EXPECT_FLOAT_EQ(clip.local_transforms.at(30).translation.z, -2.f);
    EXPECT_FLOAT_EQ(clip.local_transforms.at(60).translation.y, 2.f);
    EXPECT_EQ(clip.local_transforms.at(61).rotation, nori::math::quat::identity);
}

TEST_F(import_test, import_model_imports_skin)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());

    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->skins.size(), 1u);
    ASSERT_EQ(decoded->skins.front().joints.size(), 1u);
    EXPECT_EQ(decoded->skins.front().joints.front().inverse_bind_matrix, nori::math::mat4::identity);
    EXPECT_EQ(decoded->nodes.at(1).skin_index, 0u);
}

TEST_F(import_test, import_model_imports_material)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize());

    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->materials.size(), 1u);
    EXPECT_EQ(decoded->materials.at(0).alpha, nori::resource::model::alpha_mode::mask);
    EXPECT_TRUE(decoded->materials.at(0).double_sided);
    EXPECT_EQ(decoded->meshes.at(0).primitives.at(0).material_index, 0u);
}

TEST_F(import_test, imported_model_manifest_uses_current_format_version)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const auto manifest{nori::resource::get<nori::resource::binary>(path).value()};
    EXPECT_EQ(manifest.data.at(0), std::byte{3});
}

TEST_F(import_test, imported_animation_binary_stores_all_frames)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const auto animation{nori::resource::get<nori::resource::binary>(path + "/animation/walk").value()};
    EXPECT_EQ(animation.data.size(), 8 + 62 * 40);
}

TEST_F(import_test, import_model_removes_stale_animation_on_reimport)
{
    const std::string path{lhs_ + "::character"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", NORI_GLTF_PATH}}}}));
    const std::filesystem::path file{workdir_ / "static.gltf"};
    write_text(file, R"({"asset":{"version":"2.0"},"nodes":[{}]})");
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", file.generic_string()}}}}));
    EXPECT_FALSE(nori::resource::find(path + "/animation/walk"));
}

TEST_F(import_test, import_model_decodes_pbr_material_properties)
{
    const std::filesystem::path source{write_textured_gltf(workdir_)};
    const std::string path{lhs_ + "::textured"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", source.generic_string()}}}}));
    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->materials.size(), 1u);
    const nori::resource::model::material& material{decoded->materials.at(0)};
    EXPECT_FLOAT_EQ(material.metalness, 0.25f);
    EXPECT_FLOAT_EQ(material.roughness, 0.75f);
    EXPECT_FLOAT_EQ(material.normal_scale, 0.125f);
    EXPECT_FLOAT_EQ(material.occlusion_strength, 0.5f);
    EXPECT_FLOAT_EQ(material.emission.y, 1.f);
    EXPECT_EQ(material.occlusion_texture_index, material.metallic_roughness_texture_index);
}

TEST_F(import_test, import_model_imports_external_textures)
{
    const std::filesystem::path source{write_textured_gltf(workdir_)};
    const std::string path{lhs_ + "::textured"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", source.generic_string()}}}}));
    const auto decoded{nori::resource::get<nori::resource::model>(path)};
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->textures.size(), 3u);
    const nori::resource::model::material& material{decoded->materials.at(0)};
    EXPECT_EQ(decoded->textures.at(material.base_color_texture_index.value()).format, nori::resource::image_format::bc7_unorm_srgb);
    EXPECT_EQ(decoded->textures.at(material.normal_texture_index.value()).format, nori::resource::image_format::bc5_unorm);
    EXPECT_EQ(decoded->textures.at(material.occlusion_texture_index.value()).format, nori::resource::image_format::bc7_unorm);
}

TEST_F(import_test, model_query_rejects_non_image_texture)
{
    const std::filesystem::path source{write_textured_gltf(workdir_)};
    const std::string path{lhs_ + "::textured"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", source.generic_string()}}}}));
    const auto texture{nori::resource::find(path + "/texture/0")};
    ASSERT_TRUE(texture);
    ASSERT_TRUE(nori::resource::set(*texture, nori::resource::binary{}));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(path), std::unexpected{nori::resource::error_code::type_mismatch});
}

TEST_F(import_test, model_query_rejects_missing_texture)
{
    const std::filesystem::path source{write_textured_gltf(workdir_)};
    const std::string path{lhs_ + "::textured"};
    ASSERT_TRUE(call("import", {{"type", "model"}, {"path", path}, {"source", {{"model", source.generic_string()}}}}));
    const auto texture{nori::resource::find(path + "/texture/0")};
    ASSERT_TRUE(texture);
    ASSERT_TRUE(nori::resource::remove(*texture));
    EXPECT_EQ(nori::resource::get<nori::resource::model>(path), std::unexpected{nori::resource::error_code::not_found});
}

TEST_F(import_test, import_image_stores_rgba_pixels)
{
    const std::vector<unsigned char> png{nori_test::red_png.begin(), nori_test::red_png.end()};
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
}

TEST_F(import_test, import_image_rejects_unsupported_format)
{
    const std::vector<unsigned char> png{nori_test::red_png.begin(), nori_test::red_png.end()};
    write_bytes(image_path_, png);

    const auto bad_format{call("import", {{"type", "image"}, {"path", lhs_ + "::bad-format"}, {"source", image_path_.generic_string()}, {"format", "bc3"}})};
    ASSERT_FALSE(bad_format);
    EXPECT_EQ(bad_format.error().code, nori::cli::error_code::invalid_argument);
    EXPECT_FALSE(nori::resource::find(lhs_ + "::bad-format"));
}

TEST_F(import_test, import_image_rejects_truncated_png)
{
    std::vector<unsigned char> png{nori_test::red_png.begin(), nori_test::red_png.end()};
    png.resize(33);
    write_bytes(image_path_, png);

    const auto invalid{call("import", {{"type", "image"}, {"path", lhs_ + "::invalid"}, {"source", image_path_.generic_string()}})};
    ASSERT_FALSE(invalid);
    EXPECT_EQ(invalid.error().code, nori::cli::error_code::invalid_format);
    EXPECT_FALSE(nori::resource::find(lhs_ + "::invalid"));
}

TEST_F(import_test, failed_image_import_preserves_existing_value)
{
    std::vector<unsigned char> png{nori_test::red_png.begin(), nori_test::red_png.end()};
    write_bytes(image_path_, png);
    ASSERT_TRUE(call("import", {{"type", "image"}, {"path", lhs_ + "::image"}, {"source", image_path_.generic_string()}}));

    png.resize(33);
    write_bytes(image_path_, png);
    const auto invalid{call("import", {{"type", "image"}, {"path", lhs_ + "::image"}, {"source", image_path_.generic_string()}})};
    ASSERT_FALSE(invalid);
    const auto preserved{nori::resource::get<nori::resource::image_view>(lhs_ + "::image").value()};
    ASSERT_EQ(preserved.data.size(), 32u);
    constexpr std::array pixel{std::byte{255}, std::byte{0}, std::byte{0}, std::byte{128}};
    EXPECT_TRUE(std::equal(pixel.begin(), pixel.end(), preserved.data.begin()));
}

TEST_F(import_test, import_shader_compiles_includes_into_a_directx_container)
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

TEST_F(import_test, import_rejects_unknown_import_type)
{
    const std::string path{lhs_ + "::preserved"};
    ASSERT_TRUE(call("set", {{"path", path}, {"type", "string"}, {"value", "value"}}));

    const auto unknown_type{call("import", {{"type", "texture"}, {"path", path}, {"source", binary_path_.generic_string()}})};
    ASSERT_FALSE(unknown_type);
    EXPECT_EQ(unknown_type.error().code, nori::cli::error_code::invalid_argument);
    EXPECT_EQ(nori::resource::get<std::string>(path).value(), "value");
}

TEST_F(import_test, import_rejects_missing_source_file)
{
    const std::string path{lhs_ + "::preserved"};
    ASSERT_TRUE(call("set", {{"path", path}, {"type", "string"}, {"value", "value"}}));

    const auto missing_file{call("import", {{"type", "binary"}, {"path", path}, {"source", "does-not-exist.bin"}})};
    ASSERT_FALSE(missing_file);
    EXPECT_EQ(missing_file.error().code, nori::cli::error_code::io_error);
    EXPECT_EQ(nori::resource::get<std::string>(path).value(), "value");
}

TEST_F(import_test, import_rejects_unrecognized_model_source)
{
    const std::string path{lhs_ + "::preserved"};
    ASSERT_TRUE(call("set", {{"path", path}, {"type", "string"}, {"value", "value"}}));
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
}

TEST_F(import_test, import_preserves_children_on_reimport)
{
    const std::string path{lhs_ + "::value"};
    write_bytes(binary_path_, {0, 1, 2, 3});
    ASSERT_TRUE(call("import", {{"type", "binary"}, {"path", path}, {"source", binary_path_.generic_string()}}));
    ASSERT_TRUE(call("set", {{"path", path + "/keep"}, {"type", "string"}, {"value", "keep"}}));

    ASSERT_TRUE(call("import", {{"type", "binary"}, {"path", path}, {"source", binary_path_.generic_string()}}));
    EXPECT_TRUE(call("exists", {{"path", path + "/keep"}})->get<bool>());
}

TEST_F(import_test, import_audio_cooks_and_reports_metadata)
{
    const std::filesystem::path wav_path{workdir_ / "sfx.wav"};
    const std::vector<std::byte> wav{nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 48000, 16), nori_test::make_silent_pcm_bytes(2, 1, 640))};
    std::ofstream{wav_path, std::ios::binary}.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));

    ASSERT_TRUE(call("import", {{"type", "audio"}, {"path", lhs_ + "::sfx"}, {"source", wav_path.generic_string()}}));
    const auto sfx_meta{call("get", {{"path", lhs_ + "::sfx"}})};
    ASSERT_TRUE(sfx_meta);
    EXPECT_EQ(sfx_meta->at("type"), "audio");
    EXPECT_EQ(sfx_meta->at("format"), "pcm-s16");
    EXPECT_EQ(sfx_meta->at("sample_rate"), 48000u);
    EXPECT_EQ(sfx_meta->at("channels"), 1u);
    EXPECT_EQ(sfx_meta->at("frame_count"), 640u);
    EXPECT_EQ(sfx_meta->at("size"), 1280u);

    const auto tree_meta{call("tree", {{"path", lhs_}})};
    ASSERT_TRUE(tree_meta);
    ASSERT_TRUE(tree_meta->contains("children"));
    const nlohmann::ordered_json& children{tree_meta->at("children")};
    const auto sfx_it{std::find_if(children.begin(), children.end(), [](const auto& node)
    {
        return node.at("name") == "sfx";
    })};
    ASSERT_NE(sfx_it, children.end());
    EXPECT_EQ(sfx_it->at("type"), "audio");
    EXPECT_EQ(sfx_it->at("format"), "pcm-s16");
    EXPECT_EQ(sfx_it->at("sample_rate"), 48000u);
    EXPECT_EQ(sfx_it->at("channels"), 1u);
    EXPECT_EQ(sfx_it->at("frame_count"), 640u);
    EXPECT_EQ(sfx_it->at("size"), 1280u);

    const std::filesystem::path flac_path{workdir_ / "bgm.flac"};
    const std::vector<std::byte> flac{nori_test::make_silent_flac(2, 48000, 1200)};
    std::ofstream{flac_path, std::ios::binary}.write(reinterpret_cast<const char*>(flac.data()), static_cast<std::streamsize>(flac.size()));

    ASSERT_TRUE(call("import", {{"type", "audio"}, {"path", lhs_ + "::bgm"}, {"source", flac_path.generic_string()}}));
    const auto bgm_meta{call("get", {{"path", lhs_ + "::bgm"}})};
    ASSERT_TRUE(bgm_meta);
    EXPECT_EQ(bgm_meta->at("format"), "flac");
    EXPECT_EQ(bgm_meta->at("channels"), 2u);
    EXPECT_EQ(bgm_meta->at("frame_count"), 1200u);

    const std::filesystem::path mp3_path{workdir_ / "voice.mp3"};
    const std::vector<std::byte> mp3{nori_test::make_silent_mp3(4)};
    std::ofstream{mp3_path, std::ios::binary}.write(reinterpret_cast<const char*>(mp3.data()), static_cast<std::streamsize>(mp3.size()));

    ASSERT_TRUE(call("import", {{"type", "audio"}, {"path", lhs_ + "::voice"}, {"source", mp3_path.generic_string()}, {"format", "pcm-f32"}}));
    const auto voice_meta{call("get", {{"path", lhs_ + "::voice"}})};
    ASSERT_TRUE(voice_meta);
    EXPECT_EQ(voice_meta->at("format"), "pcm-f32");
    EXPECT_GT(voice_meta->at("frame_count").get<std::uint64_t>(), 0u);

    ASSERT_TRUE(call("import", {{"type", "audio"}, {"path", rhs_ + "::sfx"}, {"source", wav_path.generic_string()}}));
    const auto same_diff{call("diff", {{"before", lhs_ + "::sfx"}, {"after", rhs_ + "::sfx"}})};
    ASSERT_TRUE(same_diff);
    EXPECT_TRUE(same_diff->empty());

    ASSERT_TRUE(call("import", {{"type", "audio"}, {"path", rhs_ + "::sfx"}, {"source", wav_path.generic_string()}, {"format", "pcm-f32"}}));
    const auto changed_diff{call("diff", {{"before", lhs_ + "::sfx"}, {"after", rhs_ + "::sfx"}})};
    ASSERT_TRUE(changed_diff);
    EXPECT_EQ(changed_diff->size(), 1u);
}

TEST_F(import_test, import_audio_rejects_invalid_format_and_data)
{
    const std::filesystem::path wav_path{workdir_ / "sfx.wav"};
    const std::vector<std::byte> wav{nori_test::make_wav(nori_test::make_fmt_payload(1, 1, 48000, 16), nori_test::make_silent_pcm_bytes(2, 1, 640))};
    std::ofstream{wav_path, std::ios::binary}.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));

    const auto bad_format{call("import", {{"type", "audio"}, {"path", lhs_ + "::bad"}, {"source", wav_path.generic_string()}, {"format", "ogg"}})};
    ASSERT_FALSE(bad_format);
    EXPECT_EQ(bad_format.error().code, nori::cli::error_code::invalid_argument);

    const auto wav_to_mp3{call("import", {{"type", "audio"}, {"path", lhs_ + "::bad"}, {"source", wav_path.generic_string()}, {"format", "mp3"}})};
    ASSERT_FALSE(wav_to_mp3);
    EXPECT_EQ(wav_to_mp3.error().code, nori::cli::error_code::unsupported_format);

    const std::filesystem::path corrupt_path{workdir_ / "corrupt.flac"};
    std::vector<std::byte> truncated{nori_test::make_silent_flac(1, 48000, 1200)};
    truncated.resize(truncated.size() - 4);
    std::ofstream{corrupt_path, std::ios::binary}.write(reinterpret_cast<const char*>(truncated.data()), static_cast<std::streamsize>(truncated.size()));

    const auto corrupt{call("import", {{"type", "audio"}, {"path", lhs_ + "::bad"}, {"source", corrupt_path.generic_string()}})};
    ASSERT_FALSE(corrupt);
    EXPECT_EQ(corrupt.error().code, nori::cli::error_code::invalid_format);

    const auto audio_with_quality{call("import", {{"type", "audio"}, {"path", lhs_ + "::bad"}, {"source", wav_path.generic_string()}, {"quality", "quick"}})};
    ASSERT_FALSE(audio_with_quality);
    EXPECT_EQ(audio_with_quality.error().code, nori::cli::error_code::invalid_argument);

    write_bytes(binary_path_, {0, 1, 2, 3});
    const auto binary_with_format{call("import", {{"type", "binary"}, {"path", lhs_ + "::bad"}, {"source", binary_path_.generic_string()}, {"format", "pcm-s16"}})};
    ASSERT_FALSE(binary_with_format);
    EXPECT_EQ(binary_with_format.error().code, nori::cli::error_code::invalid_argument);

    const auto set_audio{call("set", {{"path", lhs_ + "::bad"}, {"type", "audio"}})};
    ASSERT_FALSE(set_audio);
    EXPECT_EQ(set_audio.error().code, nori::cli::error_code::invalid_argument);
}
} // namespace
