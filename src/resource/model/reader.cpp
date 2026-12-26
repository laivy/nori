#include <algorithm>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <nori/resource/path.hpp>

#include "../codec/format.hpp"
#include "../context.hpp"
#include "format.hpp"
#include "reader.hpp"

namespace
{
class model_reader
{
public:
    explicit model_reader(std::span<const std::byte> data) :
        data_{data},
        is_valid_{true}
    {
    }

    template <typename T>
    T read()
    {
        const std::span<const std::byte> bytes{take(sizeof(T))};
        if (bytes.empty())
        {
            return T{};
        }
        std::span<const std::byte> view{bytes};
        if constexpr (std::same_as<T, float>)
        {
            return std::bit_cast<float>(nori::resource::codec::decode_scalar<std::uint32_t>(view));
        }
        else
        {
            return nori::resource::codec::decode_scalar<T>(view);
        }
    }

    std::string read_string()
    {
        const std::span<const std::byte> bytes{take(read<std::uint32_t>())};
        if (bytes.empty())
        {
            return {};
        }
        return std::string{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    template <typename F>
    auto read_array(std::uint64_t count, std::size_t element_size, F read_item)
    {
        std::vector<std::invoke_result_t<F, model_reader&>> values;
        if (count > data_.size() / element_size)
        {
            is_valid_ = false;
        }
        if (is_valid_)
        {
            values.reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i{}; i < count && is_valid_; ++i)
            {
                values.push_back(read_item(*this));
            }
        }
        return values;
    }

    bool is_finished() const
    {
        return is_valid_ && data_.empty();
    }

private:
    std::span<const std::byte> take(std::uint64_t size)
    {
        if (!is_valid_ || size > data_.size())
        {
            is_valid_ = false;
            return {};
        }
        const std::size_t count{static_cast<std::size_t>(size)};
        const std::span<const std::byte> bytes{data_.first(count)};
        data_ = data_.subspan(count);
        return bytes;
    }

    std::span<const std::byte> data_;
    bool is_valid_;
};

std::uint32_t read_index(model_reader& reader)
{
    return reader.read<std::uint32_t>();
}

std::optional<std::uint32_t> read_optional_index(model_reader& reader)
{
    const std::uint32_t index{read_index(reader)};
    if (index == nori::resource::model_codec::missing_index)
    {
        return std::nullopt;
    }
    return index;
}

nori::math::vec3 read_vec3(model_reader& reader)
{
    return nori::math::vec3{reader.read<float>(), reader.read<float>(), reader.read<float>()};
}

nori::math::vec4 read_vec4(model_reader& reader)
{
    return nori::math::vec4{reader.read<float>(), reader.read<float>(), reader.read<float>(), reader.read<float>()};
}

nori::math::quat read_quat(model_reader& reader)
{
    return nori::math::quat{reader.read<float>(), reader.read<float>(), reader.read<float>(), reader.read<float>()};
}

nori::resource::model::transform read_transform(model_reader& reader)
{
    return nori::resource::model::transform{read_vec3(reader), read_quat(reader), read_vec3(reader)};
}

nori::resource::model::node read_node(model_reader& reader)
{
    return nori::resource::model::node{
        .name = reader.read_string(),
        .parent_index = read_optional_index(reader),
        .mesh_index = read_optional_index(reader),
        .skin_index = read_optional_index(reader),
        .local_transform = read_transform(reader)
    };
}

nori::resource::model::material read_material(model_reader& reader)
{
    return nori::resource::model::material{
        .name = reader.read_string(),
        .base_color = read_vec4(reader),
        .metalness = reader.read<float>(),
        .roughness = reader.read<float>(),
        .normal_scale = reader.read<float>(),
        .occlusion_strength = reader.read<float>(),
        .emission = read_vec3(reader),
        .base_color_texture_index = read_optional_index(reader),
        .metallic_roughness_texture_index = read_optional_index(reader),
        .normal_texture_index = read_optional_index(reader),
        .occlusion_texture_index = read_optional_index(reader),
        .emission_texture_index = read_optional_index(reader),
        .alpha = nori::resource::model::alpha_mode{read_index(reader)},
        .alpha_cutoff = reader.read<float>(),
        .double_sided = read_index(reader) != 0
    };
}

nori::resource::model::vertex read_vertex(model_reader& reader)
{
    return nori::resource::model::vertex{
        .position = read_vec3(reader),
        .normal = read_vec3(reader),
        .tangent = read_vec3(reader),
        .tangent_sign = reader.read<float>(),
        .uv = {reader.read<float>(), reader.read<float>()},
        .joint_indices = {read_index(reader), read_index(reader), read_index(reader), read_index(reader)},
        .joint_weights = {reader.read<float>(), reader.read<float>(), reader.read<float>(), reader.read<float>()}
    };
}

nori::resource::model::joint read_joint(model_reader& reader)
{
    const std::uint32_t node_index{read_index(reader)};
    return nori::resource::model::joint{
        .node_index = node_index,
        .inverse_bind_matrix = {
            reader.read<float>(), reader.read<float>(), reader.read<float>(), 0.0f,
            reader.read<float>(), reader.read<float>(), reader.read<float>(), 0.0f,
            reader.read<float>(), reader.read<float>(), reader.read<float>(), 0.0f,
            reader.read<float>(), reader.read<float>(), reader.read<float>(), 1.0f
        }
    };
}

nori::resource::model::skin read_skin(model_reader& reader)
{
    return nori::resource::model::skin{reader.read_array(read_index(reader), nori::resource::model_codec::joint_size, read_joint)};
}

nori::resource::model::primitive read_primitive(model_reader& reader)
{
    return nori::resource::model::primitive{read_index(reader), read_index(reader), read_optional_index(reader)};
}

nori::resource::result<nori::resource::model::mesh> read_mesh(nori::resource::binary_view bytes, std::size_t material_count)
{
    model_reader reader{bytes.data};
    nori::resource::model::mesh value{
        .name = reader.read_string(),
        .vertices = reader.read_array(read_index(reader), nori::resource::model_codec::vertex_size, read_vertex),
        .indices = reader.read_array(read_index(reader), sizeof(std::uint32_t), read_index),
        .primitives = reader.read_array(read_index(reader), nori::resource::model_codec::primitive_size, read_primitive)
    };
    if (!reader.is_finished() || !nori::resource::model_codec::is_valid_mesh(value, material_count))
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    return value;
}

nori::resource::result<nori::resource::model::animation> read_animation(nori::resource::binary_view bytes, std::size_t node_count)
{
    model_reader reader{bytes.data};
    const float rate{reader.read<float>()};
    const std::uint32_t frame_count{read_index(reader)};
    if (!std::isfinite(rate) || rate <= 0.0f || frame_count == 0 || node_count == 0)
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    std::vector<nori::resource::model::transform> samples{reader.read_array(std::uint64_t{frame_count} * node_count, nori::resource::model_codec::transform_size, read_transform)};
    if (!reader.is_finished())
    {
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
    return nori::resource::model::animation{{}, rate, frame_count, std::move(samples)};
}

std::string read_name(model_reader& reader)
{
    return reader.read_string();
}

template <typename T>
nori::resource::result<T> get_subpath(nori::resource::context& ctx, nori::resource::handle parent, const nori::resource::path& subpath)
{
    const auto found{ctx.find(parent, subpath)};
    if (!found)
    {
        return std::unexpected{found.error()};
    }
    return ctx.get<T>(*found);
}

template <typename T>
nori::resource::result<void> read_children(nori::resource::context& ctx, nori::resource::handle parent, std::string_view category, std::span<const std::string> names, std::vector<T>& values, std::size_t reference_count, nori::resource::result<T> (*read_child)(nori::resource::binary_view, std::size_t))
{
    values.reserve(names.size());
    for (const auto& name : names)
    {
        const auto bytes{get_subpath<nori::resource::binary_view>(ctx, parent, nori::resource::path{category} / name)};
        if (!bytes)
        {
            return std::unexpected{bytes.error()};
        }
        auto value{read_child(*bytes, reference_count)};
        if (!value)
        {
            return std::unexpected{value.error()};
        }
        values.push_back(std::move(*value));
    }
    return {};
}
} // namespace

namespace nori::resource::model_codec
{
result<model> read(context& ctx, handle target)
{
    if (target == ctx.root_of(target))
    {
        return std::unexpected{error_code::type_mismatch};
    }

    const auto bytes{ctx.get<binary_view>(target)};
    if (!bytes)
    {
        return std::unexpected{bytes.error()};
    }

    model_reader manifest{bytes->data};
    if (read_index(manifest) != version)
    {
        return std::unexpected{error_code::invalid_format};
    }

    model value;
    value.nodes = manifest.read_array(read_index(manifest), min_node_size, read_node);
    const std::vector<std::string> mesh_names{manifest.read_array(read_index(manifest), sizeof(std::uint32_t), read_name)};
    value.skins = manifest.read_array(read_index(manifest), sizeof(std::uint32_t), read_skin);
    value.materials = manifest.read_array(read_index(manifest), min_material_size, read_material);
    const std::vector<std::string> texture_names{manifest.read_array(read_index(manifest), sizeof(std::uint32_t), read_name)};
    const std::vector<std::string> animation_names{manifest.read_array(read_index(manifest), sizeof(std::uint32_t), read_name)};
    for (const auto names : {&mesh_names, &texture_names, &animation_names})
    {
        if (std::ranges::any_of(*names, [](const auto& name)
        {
            return !is_valid_property_name(name);
        }))
        {
            return std::unexpected{error_code::invalid_format};
        }
    }
    if (!manifest.is_finished() || !has_valid_references(value, mesh_names.size(), texture_names.size()))
    {
        return std::unexpected{error_code::invalid_format};
    }

    value.textures.reserve(texture_names.size());
    for (const auto& name : texture_names)
    {
        auto texture{get_subpath<image>(ctx, target, path{textures} / name)};
        if (!texture)
        {
            return std::unexpected{texture.error()};
        }
        value.textures.push_back(std::move(*texture));
    }
    if (const auto res{read_children(ctx, target, meshes, mesh_names, value.meshes, value.materials.size(), read_mesh)}; !res)
    {
        return std::unexpected{res.error()};
    }
    if (const auto res{read_children(ctx, target, animations, animation_names, value.animations, value.nodes.size(), read_animation)}; !res)
    {
        return std::unexpected{res.error()};
    }
    for (std::size_t i{}; i < value.animations.size(); ++i)
    {
        value.animations[i].name = animation_names[i];
    }
    if (!has_valid_joint_indices(value))
    {
        return std::unexpected{error_code::invalid_format};
    }
    return value;
}
} // namespace nori::resource::model_codec
