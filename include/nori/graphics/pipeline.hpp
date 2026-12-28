#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include <nori/core/handle.hpp>
#include <nori/graphics/compare_op.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics::resource
{
class pipeline_manager;
} // namespace nori::graphics::resource

namespace nori::graphics::detail
{
struct shader_tag;
struct render_pipeline_tag;
struct compute_pipeline_tag;

struct shader_deleter
{
    void operator()(core::basic_handle<shader_tag> handle) const;

    resource::pipeline_manager* owner;
};

struct render_pipeline_deleter
{
    void operator()(core::basic_handle<render_pipeline_tag> handle) const;

    resource::pipeline_manager* owner;
};

struct compute_pipeline_deleter
{
    void operator()(core::basic_handle<compute_pipeline_tag> handle) const;

    resource::pipeline_manager* owner;
};
} // namespace nori::graphics::detail

namespace nori::graphics
{
using shader_handle = core::basic_handle<detail::shader_tag>;
using unique_shader_handle = core::unique_handle<shader_handle, detail::shader_deleter>;

using render_pipeline_handle = core::basic_handle<detail::render_pipeline_tag>;
using unique_render_pipeline_handle = core::unique_handle<render_pipeline_handle, detail::render_pipeline_deleter>;

using compute_pipeline_handle = core::basic_handle<detail::compute_pipeline_tag>;
using unique_compute_pipeline_handle = core::unique_handle<compute_pipeline_handle, detail::compute_pipeline_deleter>;

enum class shader_stage : std::uint8_t
{
    none = 0,
    vertex = 1 << 0,
    pixel = 1 << 1,
    compute = 1 << 2
};

constexpr shader_stage operator|(shader_stage lhs, shader_stage rhs)
{
    return shader_stage{static_cast<std::uint8_t>(std::to_underlying(lhs) | std::to_underlying(rhs))};
}

constexpr shader_stage operator&(shader_stage lhs, shader_stage rhs)
{
    return shader_stage{static_cast<std::uint8_t>(std::to_underlying(lhs) & std::to_underlying(rhs))};
}

enum class shader_binding_type
{
    constant_buffer,
    buffer_srv,
    buffer_uav,
    texture_srv,
    texture_uav,
    sampler
};

struct shader_binding
{
    shader_binding_type type;
    std::uint32_t shader_register;
    shader_stage visibility;
};

enum class input_element_format
{
    float1,
    float2,
    float3,
    float4,
    uint1,
    uint2,
    uint3,
    uint4,
    int1,
    int2,
    int3,
    int4
};

struct input_element
{
    std::string_view semantic_name;
    std::uint32_t semantic_index;
    input_element_format format;
    std::uint32_t offset;
};

struct input_layout
{
    std::uint32_t stride;
    std::span<const input_element> elements;
};

enum class primitive_topology
{
    point_list,
    line_list,
    line_strip,
    triangle_list,
    triangle_strip
};

enum class fill_mode
{
    solid,
    wireframe
};

enum class cull_mode
{
    none,
    front,
    back
};

enum class front_face
{
    clockwise,
    counter_clockwise
};

struct rasterizer_desc
{
    fill_mode fill;
    cull_mode cull;
    front_face front;
    std::int32_t depth_bias;
    float depth_bias_clamp;
    float slope_scaled_depth_bias;
};

struct depth_desc
{
    bool write_enabled;
    compare_op comparison;
};

enum class stencil_op
{
    keep,
    zero,
    replace,
    increment_saturate,
    decrement_saturate,
    invert,
    increment,
    decrement
};

struct stencil_op_desc
{
    stencil_op fail_op;
    stencil_op depth_fail_op;
    stencil_op pass_op;
    compare_op comparison;
};

struct stencil_desc
{
    std::uint8_t read_mask;
    std::uint8_t write_mask;
    stencil_op_desc front;
    stencil_op_desc back;
};

enum class blend_factor
{
    zero,
    one,
    source_alpha,
    inverse_source_alpha,
    destination_alpha,
    inverse_destination_alpha
};

enum class blend_op
{
    add,
    subtract,
    reverse_subtract,
    minimum,
    maximum
};

enum class color_write_mask : std::uint8_t
{
    none = 0,
    red = 1 << 0,
    green = 1 << 1,
    blue = 1 << 2,
    alpha = 1 << 3,
    all = 0x0F
};

constexpr color_write_mask operator|(color_write_mask lhs, color_write_mask rhs)
{
    return color_write_mask{static_cast<std::uint8_t>(std::to_underlying(lhs) | std::to_underlying(rhs))};
}

constexpr color_write_mask operator&(color_write_mask lhs, color_write_mask rhs)
{
    return color_write_mask{static_cast<std::uint8_t>(std::to_underlying(lhs) & std::to_underlying(rhs))};
}

struct render_target_blend_desc
{
    bool enabled;
    blend_factor source_color;
    blend_factor destination_color;
    blend_op color_operation;
    blend_factor source_alpha;
    blend_factor destination_alpha;
    blend_op alpha_operation;
    color_write_mask write_mask;
};

struct render_pipeline_desc
{
    shader_handle vertex_shader;
    shader_handle pixel_shader;
    std::span<const shader_binding> bindings;
    std::span<const texture_format> render_target_formats;
    std::optional<texture_format> depth_stencil_format;
    input_layout layout;
    primitive_topology topology;
    rasterizer_desc rasterizer;
    std::optional<depth_desc> depth;
    std::optional<stencil_desc> stencil;
    std::span<const render_target_blend_desc> render_target_blends;
    std::uint32_t sample_count;
};

struct compute_pipeline_desc
{
    shader_handle compute_shader;
    std::span<const shader_binding> bindings;
};
} // namespace nori::graphics
