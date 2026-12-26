#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "format.hpp"
#include "rendering/renderer.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/texture_manager.hpp"
#include "shader/primitive_ps.hpp"
#include "shader/primitive_vs.hpp"

namespace
{
enum class primitive_type : std::uint32_t
{
    texture,
    rectangle,
    ellipse,
    polygon,
    polyline
};

struct primitive_instance
{
    primitive_type type;
    float padding;

    nori::math::mat3x2 transform;
    nori::math::vec2 size;

    nori::math::vec2 half_size;
    float radius;
    float outline_width;

    nori::math::vec2 uv_start;
    nori::math::vec2 uv_end;
    nori::math::vec2 half_texel;

    std::uint32_t first_edge;
    std::uint32_t edge_count;
    nori::graphics::line_cap cap;
    nori::graphics::line_join join;

    nori::math::vec4 color;
};

static_assert(sizeof(primitive_instance) == 112);

struct primitive_view
{
    nori::math::vec2 center;
    nori::math::vec2 half_size;
    nori::math::vec2 padding;
};

primitive_view make_view(const nori::math::mat3x2& matrix, nori::math::vec2 target_size, nori::math::vec2 viewport_size)
{
    if (viewport_size.x == 0.0f || viewport_size.y == 0.0f || nori::math::determinant(matrix) == 0.0f)
    {
        return {};
    }

    const nori::math::vec2 center{target_size * 0.5f};
    const nori::math::vec2 padding{center / viewport_size};
    if (matrix == nori::math::mat3x2::identity)
    {
        return primitive_view{center, center, padding};
    }

    const nori::math::mat3x2 inverse{nori::math::inverse(matrix)};
    const auto extent = [&](nori::math::vec2 size)
    {
        return nori::math::vec2{
            size.x * std::abs(inverse.m11) + size.y * std::abs(inverse.m21),
            size.x * std::abs(inverse.m12) + size.y * std::abs(inverse.m22)
        };
    };
    return primitive_view{nori::math::transform_point(center, inverse), extent(center), extent(padding)};
}

std::optional<primitive_instance> make_line(const nori::graphics::line_draw_desc& desc, const primitive_view& view)
{
    if (desc.width == 0.0f || desc.start == desc.end)
    {
        return std::nullopt;
    }

    const double delta_x{static_cast<double>(desc.end.x) - desc.start.x};
    const double delta_y{static_cast<double>(desc.end.y) - desc.start.y};
    const double length{std::hypot(delta_x, delta_y)};
    const double tangent_x{delta_x / length};
    const double tangent_y{delta_y / length};
    const double padding_x{std::abs(tangent_x) * view.padding.x + std::abs(tangent_y) * view.padding.y};
    const double padding_y{std::abs(tangent_y) * view.padding.x + std::abs(tangent_x) * view.padding.y};
    const double radius_x{std::abs(tangent_x) * view.half_size.x + std::abs(tangent_y) * view.half_size.y + padding_x};
    const double radius_y{std::abs(tangent_y) * view.half_size.x + std::abs(tangent_x) * view.half_size.y + padding_y};
    const double center_projection{view.center.x * tangent_x + view.center.y * tangent_y};
    const double first{desc.start.x * tangent_x + desc.start.y * tangent_y - center_projection};
    const double last{desc.end.x * tangent_x + desc.end.y * tangent_y - center_projection};
    const double normal_offset{(desc.start.y * delta_x - desc.start.x * delta_y) / length + view.center.x * tangent_y - view.center.y * tangent_x};
    const double half_width{static_cast<double>(desc.width) * 0.5};
    // 보이지 않는 끝을 AA 영역 바깥에서 잘라 GPU 보간 좌표의 정밀도 유지
    const double extension{desc.cap == nori::graphics::line_cap::butt ? 0.0 : half_width};
    const double radius{desc.cap == nori::graphics::line_cap::round ? half_width : 0.0};
    const double min_x{std::max(first - extension, -radius_x - radius)};
    const double max_x{std::min(last + extension, radius_x + radius)};
    const double min_y{std::max(normal_offset - half_width, -radius_y - radius)};
    const double max_y{std::min(normal_offset + half_width, radius_y + radius)};
    if (min_x >= max_x || min_y >= max_y)
    {
        return std::nullopt;
    }

    const nori::math::vec2 tangent{static_cast<float>(tangent_x), static_cast<float>(tangent_y)};
    const nori::math::vec2 half_size{static_cast<float>((max_x - min_x) * 0.5), static_cast<float>((max_y - min_y) * 0.5)};
    const nori::math::vec2 padding{static_cast<float>(padding_x), static_cast<float>(padding_y)};
    const double center_x{(min_x + max_x) * 0.5};
    const double center_y{(min_y + max_y) * 0.5};
    const nori::math::vec2 center{
        static_cast<float>(view.center.x + tangent_x * center_x - tangent_y * center_y),
        static_cast<float>(view.center.y + tangent_y * center_x + tangent_x * center_y),
    };
    return primitive_instance{
        .type = primitive_type::rectangle,
        .transform = {tangent.x, tangent.y, -tangent.y, tangent.x, center.x, center.y},
        .size = half_size + padding,
        .half_size = half_size,
        .radius = static_cast<float>(radius),
        .color = desc.color
    };
}

std::optional<primitive_instance> make_path(const nori::graphics::path_draw_command& desc, const primitive_view& view)
{
    const float extent{desc.radius * (desc.join == nori::graphics::line_join::miter ? 4.0f : 1.5f)};
    const nori::math::vec2 margin{view.padding + nori::math::vec2{extent, extent}};
    const nori::math::vec2 lower{nori::math::max(desc.lower - margin, view.center - view.half_size)};
    const nori::math::vec2 upper{nori::math::min(desc.upper + margin, view.center + view.half_size)};
    if (upper.x <= lower.x || upper.y <= lower.y)
    {
        return std::nullopt;
    }
    return primitive_instance{
        .type = desc.closed ? primitive_type::polygon : primitive_type::polyline,
        .transform = nori::math::translation_matrix_2d((lower + upper) * 0.5f),
        .size = (upper - lower) * 0.5f,
        .radius = desc.radius,
        .outline_width = desc.outline_width,
        .uv_start = lower,
        .uv_end = upper,
        .first_edge = desc.first_edge,
        .edge_count = desc.edge_count,
        .cap = desc.cap,
        .join = desc.join,
        .color = desc.color
    };
}

primitive_instance make_rectangle(const nori::graphics::rounded_rect_draw_desc& desc, nori::math::vec2 padding)
{
    const nori::math::vec2 half_size{desc.size * 0.5f};
    return primitive_instance{
        .type = primitive_type::rectangle,
        .transform = nori::math::translation_matrix_2d(desc.position + half_size),
        .size = half_size + padding,
        .half_size = half_size,
        .radius = std::min({desc.radius, half_size.x, half_size.y}),
        .outline_width = desc.outline_width,
        .color = desc.color
    };
}

primitive_instance make_ellipse(const nori::graphics::ellipse_draw_desc& desc, nori::math::vec2 padding)
{
    return primitive_instance{
        .type = primitive_type::ellipse,
        .transform = nori::math::translation_matrix_2d(desc.center),
        .size = desc.radii + padding,
        .half_size = desc.radii,
        .outline_width = desc.outline_width,
        .color = desc.color
    };
}

primitive_instance make_texture(const nori::graphics::texture_draw_desc& desc, const nori::graphics::resource::texture& texture, nori::graphics::texture_region source)
{
    const float width{static_cast<float>(nori::graphics::mip_extent(texture.width, source.mip_level))};
    const float height{static_cast<float>(nori::graphics::mip_extent(texture.height, source.mip_level))};
    nori::math::vec2 uv_start{static_cast<float>(source.x) / width, static_cast<float>(source.y) / height};
    nori::math::vec2 uv_end{static_cast<float>(source.x + source.width) / width, static_cast<float>(source.y + source.height) / height};
    if (desc.flip_x)
    {
        std::swap(uv_start.x, uv_end.x);
    }
    if (desc.flip_y)
    {
        std::swap(uv_start.y, uv_end.y);
    }

    const nori::math::vec2 source_size{static_cast<float>(source.width), static_cast<float>(source.height)};
    return primitive_instance{
        .type = primitive_type::texture,
        .transform = nori::math::rotation_matrix_2d(desc.rotation, desc.origin) * nori::math::translation_matrix_2d(desc.position),
        .size = desc.size == nori::math::vec2{} ? source_size : desc.size,
        .uv_start = uv_start,
        .uv_end = uv_end,
        .half_texel = desc.source ? nori::math::vec2{0.5f / width, 0.5f / height} : nori::math::vec2{},
        .color = desc.color.value_or(nori::math::vec4{1.0f, 1.0f, 1.0f, 1.0f})
    };
}
} // namespace

namespace nori::graphics::rendering
{
struct renderer::primitive_constants
{
    math::vec2 target_size;
    math::vec2 padding;
    std::array<primitive_instance, 256> instances;
};

void renderer::primitive_constants_deleter::operator()(primitive_constants* ptr) const
{
    delete ptr;
}

struct renderer::primitive_binding
{
    static primitive_binding from(const draw_operation& operation)
    {
        if (const auto desc{std::get_if<texture_draw_desc>(&operation)})
        {
            return primitive_binding{desc->texture, desc->sampler.value_or(sampler_handle{}), desc->source ? std::optional{desc->source->mip_level} : std::nullopt};
        }
        return {};
    }

    bool operator==(const primitive_binding&) const = default;

    texture_handle texture;
    sampler_handle sampler;
    std::optional<std::uint16_t> mip_level;
};

bool renderer::render_primitives(std::span<const draw_command>& commands, math::vec2 viewport_size, D3D12_GPU_VIRTUAL_ADDRESS edges)
{
    assert(active_pass_ && !commands.empty());

    if (!primitives_.batch)
    {
        primitives_.batch.reset(new primitive_constants{});
    }
    primitive_constants& batch{*primitives_.batch};
    batch.target_size = active_pass_->target_info.size;
    batch.padding = {};
    math::mat3x2 matrix{commands.front().transform};
    primitive_view view{make_view(matrix, batch.target_size, viewport_size)};
    std::uint32_t count{};
    const std::size_t state_index{commands.front().state_index};
    const primitive_binding binding{primitive_binding::from(commands.front().operation)};

    while (!commands.empty() && commands.front().state_index == state_index && count < batch.instances.size())
    {
        const draw_operation& operation{commands.front().operation};
        if (primitive_binding::from(operation) != binding)
        {
            break;
        }
        if (matrix != commands.front().transform)
        {
            matrix = commands.front().transform;
            view = make_view(matrix, batch.target_size, viewport_size);
        }
        std::optional<primitive_instance> instance;
        if (const auto desc{std::get_if<texture_draw_desc>(&operation)})
        {
            const resource::texture& texture{textures_->at(binding.texture)};
            const texture_region source{desc->source.value_or(texture_region{0, 0, texture.width, texture.height})};
            if (!texture.contains(source))
            {
                return false;
            }
            instance = make_texture(*desc, texture, source);
        }
        else if (const auto path{std::get_if<path_draw_command>(&operation)})
        {
            instance = make_path(*path, view);
        }
        else if (const auto rect{std::get_if<rounded_rect_draw_desc>(&operation)})
        {
            if (rect->size.x > 0.0f && rect->size.y > 0.0f)
            {
                instance = make_rectangle(*rect, view.padding);
            }
        }
        else if (const auto ellipse{std::get_if<ellipse_draw_desc>(&operation)})
        {
            if (ellipse->radii.x > 0.0f && ellipse->radii.y > 0.0f)
            {
                instance = make_ellipse(*ellipse, view.padding);
            }
        }
        else if (const auto line{std::get_if<line_draw_desc>(&operation)})
        {
            instance = make_line(*line, view);
        }
        else
        {
            break;
        }
        if (instance && view.half_size != math::vec2{})
        {
            instance->transform = instance->transform * matrix;
            batch.instances[count++] = *instance;
        }
        commands = commands.subspan(1);
    }
    return count == 0 || draw_primitives(batch, count, binding, edges);
}

bool renderer::render_rectangles(std::span<const rect_draw_desc> rectangles, math::vec2 offset, math::vec4 tint)
{
    assert(active_pass_);

    if (!primitives_.batch)
    {
        primitives_.batch.reset(new primitive_constants{});
    }
    primitive_constants& batch{*primitives_.batch};
    batch.target_size = active_pass_->target_info.size;
    batch.padding = {};
    while (!rectangles.empty())
    {
        const std::size_t count{std::min(rectangles.size(), batch.instances.size())};
        for (std::size_t i{0}; i < count; ++i)
        {
            const rect_draw_desc& rect{rectangles[i]};
            batch.instances[i] = primitive_instance{
                .type = primitive_type::texture,
                .transform = math::translation_matrix_2d(rect.position + offset),
                .size = rect.size,
                .color = rect.color * tint
            };
        }
        if (!draw_primitives(batch, static_cast<std::uint32_t>(count), {}, 0))
        {
            return false;
        }
        rectangles = rectangles.subspan(count);
    }
    return true;
}

bool renderer::draw_primitives(const primitive_constants& batch, std::uint32_t count, primitive_binding binding, D3D12_GPU_VIRTUAL_ADDRESS edges)
{
    auto& [texture, sampler, mip_level] = binding;
    if (texture)
    {
        const resource::texture& source{textures_->at(texture)};
        if ((source.usage & texture_usage::shader_resource) == texture_usage::none || source.sample_count != 1)
        {
            return false;
        }
        if (std::ranges::find(active_pass_->render_targets, texture, &render_target_desc::target) != active_pass_->render_targets.end() || (active_pass_->depth_stencil && active_pass_->depth_stencil->target == texture))
        {
            return false;
        }
    }
    else
    {
        if (!primitives_.white)
        {
            const auto white{textures_->create(texture_desc{texture_format::rgba8_unorm, 1, 1, 1, 1, texture_usage::shader_resource | texture_usage::copy_destination})};
            if (!white)
            {
                return false;
            }
            constexpr std::array pixel{std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
            if (!textures_->update(*white, {0, 0, 1, 1}, {pixel, 4}))
            {
                textures_->destroy(*white);
                return false;
            }
            primitives_.white = *white;
        }
        texture = primitives_.white;
    }
    if (!sampler)
    {
        if (!primitives_.sampler)
        {
            primitives_.sampler = samplers_->create({
                sampler_filter::linear,
                sampler_filter::linear,
                sampler_filter::linear,
                sampler_address_mode::clamp,
                sampler_address_mode::clamp,
                sampler_address_mode::clamp,
                1,
                std::nullopt,
                0.0f,
                D3D12_FLOAT32_MAX,
            });
            if (!primitives_.sampler)
            {
                return false;
            }
        }
        sampler = primitives_.sampler;
    }
    const render_pipeline_handle handle{primitive_pipeline()};
    if (!handle)
    {
        return false;
    }
    const std::size_t size{offsetof(primitive_constants, instances) + count * sizeof(primitive_instance)};
    const binding_command parameters{constants_command{.size = size}};
    const binding_command image{texture};
    const binding_command filter{sampler};
    command_draw_state state{
        .pipeline = handle,
        .bindings = {
            {.command = &parameters, .dirty = true},
            {.command = &image, .mip_level = mip_level, .dirty = true},
            {.command = &filter, .dirty = true}
        },
        .constants = std::as_bytes(std::span{&batch, 1}).first(size)
    };
    if (!bind_draw(state, pipelines_->at(handle)))
    {
        return false;
    }
    command_list()->SetGraphicsRootShaderResourceView(static_cast<UINT>(state.bindings.size()), edges ? edges : state.bindings.front().address);
    command_list()->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    command_list()->DrawInstanced(6, count, 0, 0);
    return true;
}

render_pipeline_handle renderer::primitive_pipeline()
{
    assert(active_pass_);

    const resource::render_target_signature& signature{active_pass_->target_info.signature};
    const auto it{std::ranges::find_if(primitives_.pipelines, [&](const primitive_resources::pipeline_entry& entry)
    {
        return signature == entry.signature;
    })};
    if (it != primitives_.pipelines.end())
    {
        return it->pipeline;
    }

    if (!primitives_.vertex_shader)
    {
        primitives_.vertex_shader = pipelines_->create_shader(std::as_bytes(std::span{primitive_vs}));
        if (!primitives_.vertex_shader)
        {
            return {};
        }
    }
    if (!primitives_.pixel_shader)
    {
        primitives_.pixel_shader = pipelines_->create_shader(std::as_bytes(std::span{primitive_ps}));
        if (!primitives_.pixel_shader)
        {
            return {};
        }
    }
    constexpr std::array bindings{
        shader_binding{shader_binding_type::constant_buffer, 0, shader_stage::vertex},
        shader_binding{shader_binding_type::texture_srv, 0, shader_stage::pixel},
        shader_binding{shader_binding_type::sampler, 0, shader_stage::pixel},
    };
    const std::vector<render_target_blend_desc> blends(signature.render_target_formats.size(), resource::premultiplied_alpha_blend);
    const render_pipeline_desc desc{
        .vertex_shader = primitives_.vertex_shader,
        .pixel_shader = primitives_.pixel_shader,
        .bindings = bindings,
        .render_target_formats = signature.render_target_formats,
        .depth_stencil_format = signature.depth_stencil_format,
        .topology = primitive_topology::triangle_list,
        .render_target_blends = blends,
        .sample_count = signature.sample_count,
    };
    constexpr std::uint32_t edge_register{1};
    const render_pipeline_handle handle{pipelines_->create_pipeline(desc, edge_register)};
    if (!handle)
    {
        return {};
    }

    primitives_.pipelines.push_back({signature, handle});
    return handle;
}
} // namespace nori::graphics::rendering
