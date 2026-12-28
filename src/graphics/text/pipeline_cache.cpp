#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>

#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "shader/text_ps.hpp"
#include "shader/text_vs.hpp"
#include "text/layout.hpp"
#include "text/pipeline_cache.hpp"

namespace nori::graphics::text
{
std::unique_ptr<pipeline_cache> pipeline_cache::create(params args)
{
    unique_sampler_handle sampler{args.samplers->create(sampler_desc{
        sampler_filter::linear,
        sampler_filter::linear,
        sampler_filter::point,
        sampler_address_mode::clamp,
        sampler_address_mode::clamp,
        sampler_address_mode::clamp,
        1,
        std::nullopt,
        0.0f,
        0.0f,
    })};
    if (!sampler)
    {
        return nullptr;
    }

    unique_shader_handle vertex_shader{args.pipelines->create_shader(std::as_bytes(std::span{text_vs}))};
    unique_shader_handle pixel_shader{args.pipelines->create_shader(std::as_bytes(std::span{text_ps}))};
    return std::unique_ptr<pipeline_cache>{new pipeline_cache{args.pipelines, std::move(vertex_shader), std::move(pixel_shader), std::move(sampler)}};
}

std::optional<render_state> pipeline_cache::prepare(const resource::render_target_signature& target, shader_handle vertex_shader, shader_handle pixel_shader)
{
    if (!vertex_shader)
    {
        vertex_shader = vertex_shader_.get();
    }
    if (!pixel_shader)
    {
        pixel_shader = pixel_shader_.get();
    }

    const auto it{std::ranges::find_if(entries_, [&](const entry& e)
    {
        return target == e.signature &&
            vertex_shader == e.vertex_shader &&
            pixel_shader == e.pixel_shader;
    })};
    if (it != entries_.end())
    {
        return render_state{it->pipeline.get(), sampler_.get()};
    }

    std::erase_if(entries_, [this](const entry& e)
    {
        return !pipelines_->contains(e.vertex_shader) || !pipelines_->contains(e.pixel_shader);
    });

    constexpr std::array bindings{
        shader_binding{shader_binding_type::constant_buffer, 0, shader_stage::vertex | shader_stage::pixel},
        shader_binding{shader_binding_type::texture_srv, 0, shader_stage::pixel},
        shader_binding{shader_binding_type::sampler, 0, shader_stage::pixel},
        shader_binding{shader_binding_type::constant_buffer, 1, shader_stage::vertex | shader_stage::pixel},
    };
    constexpr std::array elements{
        input_element{"POSITION", 0, input_element_format::float2, offsetof(vertex, position)},
        input_element{"TEXCOORD", 0, input_element_format::float2, offsetof(vertex, uv)},
        input_element{"COLOR", 0, input_element_format::float4, offsetof(vertex, color)},
        input_element{"COLOR", 1, input_element_format::float4, offsetof(vertex, outline_color)},
        input_element{"TEXCOORD", 1, input_element_format::uint1, offsetof(vertex, mode)},
        input_element{"TEXCOORD", 2, input_element_format::float1, offsetof(vertex, cluster)},
        input_element{"TEXCOORD", 3, input_element_format::float2, offsetof(vertex, pivot)},
    };
    const bool uses_default_shaders{vertex_shader == vertex_shader_.get() && pixel_shader == pixel_shader_.get()};
    const std::size_t binding_count{uses_default_shaders ? 3u : 4u};
    const std::vector<render_target_blend_desc> blends(target.render_target_formats.size(), resource::premultiplied_alpha_blend);
    unique_render_pipeline_handle handle{pipelines_->create_pipeline(render_pipeline_desc{
        .vertex_shader = vertex_shader,
        .pixel_shader = pixel_shader,
        .bindings = std::span{bindings}.first(binding_count),
        .render_target_formats = target.render_target_formats,
        .depth_stencil_format = target.depth_stencil_format,
        .layout = {sizeof(vertex), elements},
        .topology = primitive_topology::triangle_list,
        .render_target_blends = blends,
        .sample_count = target.sample_count,
    })};
    if (!handle)
    {
        return std::nullopt;
    }
    entries_.push_back(entry{target, vertex_shader, pixel_shader, std::move(handle)});
    return render_state{entries_.back().pipeline.get(), sampler_.get()};
}

pipeline_cache::pipeline_cache(resource::pipeline_manager* pipelines, unique_shader_handle vertex_shader, unique_shader_handle pixel_shader, unique_sampler_handle sampler) :
    pipelines_{pipelines},
    vertex_shader_{std::move(vertex_shader)},
    pixel_shader_{std::move(pixel_shader)},
    sampler_{std::move(sampler)}
{
}
} // namespace nori::graphics::text
