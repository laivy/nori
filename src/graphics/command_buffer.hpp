#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include <nori/graphics/buffer.hpp>
#include <nori/graphics/compute_pass.hpp>
#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/render_encoder.hpp>
#include <nori/graphics/render_pass.hpp>
#include <nori/graphics/sampler.hpp>
#include <nori/graphics/text.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics
{
struct constant_buffer_command
{
    buffer_handle buffer;
    std::uint64_t offset;
};

struct constants_command
{
    std::size_t offset;
    std::size_t size;
};

using binding_command = std::variant<std::monostate, constant_buffer_command, buffer_handle, texture_handle, sampler_handle, constants_command>;

struct binding_range
{
    bool operator==(const binding_range&) const = default;

    std::size_t offset;
    std::size_t count;
};

class binding_recorder
{
public:
    void clear();
    void set(std::uint32_t index, binding_command binding);
    bool is_dirty() const;
    binding_range record(std::vector<binding_command>& destination);

private:
    std::vector<binding_command> bindings_;
    std::optional<binding_range> recorded_;
};

struct vertex_buffer_command
{
    buffer_handle buffer;
    std::uint32_t stride;
    std::uint64_t offset;
    std::optional<std::uint64_t> size;
};

struct index_buffer_command
{
    buffer_handle buffer;
    index_format format;
    std::uint64_t offset;
    std::optional<std::uint64_t> size;
};

struct draw_state
{
    render_pipeline_handle pipeline;
    std::uint8_t stencil_reference;
    vertex_buffer_command vertex_buffer;
    index_buffer_command index_buffer;
    std::optional<viewport> view;
    std::optional<scissor_rect> scissor;
    binding_range bindings;
};

struct draw_args
{
    std::uint32_t vertex_count;
    std::uint32_t instance_count;
    std::uint32_t first_vertex;
    std::uint32_t first_instance;
};

struct draw_indexed_args
{
    std::uint32_t index_count;
    std::uint32_t instance_count;
    std::uint32_t first_index;
    std::int32_t vertex_offset;
    std::uint32_t first_instance;
};

struct path_edge
{
    math::vec2 start;
    math::vec2 end;
    math::vec2 tangent;
    float group_radius;
    std::uint32_t group_size;
};

struct path_draw_command
{
    bool closed;
    std::uint32_t first_edge;
    std::uint32_t edge_count;
    math::vec2 lower;
    math::vec2 upper;
    float radius;
    float outline_width;
    line_cap cap;
    line_join join;
    math::vec4 color;
};

struct text_draw_command
{
    text::layout_handle layout;
    math::vec2 position;
    math::vec4 color;
    shader_handle vertex_shader;
    shader_handle pixel_shader;
    constants_command constants;
};

using draw_operation = std::variant<
    draw_args,
    draw_indexed_args,
    line_draw_desc,
    path_draw_command,
    rounded_rect_draw_desc,
    ellipse_draw_desc,
    texture_draw_desc,
    text_draw_command
>;

struct draw_command
{
    std::size_t state_index;
    math::mat3x2 transform;
    draw_operation operation;
};

class render_pass_targets
{
public:
    explicit render_pass_targets(const render_pass_desc& desc);

    render_pass_desc desc() const;
    bool contains(texture_handle target) const;

private:
    std::vector<render_target_desc> colors_;
    std::optional<depth_stencil_desc> depth_stencil_;
};

class command_buffer
{
public:
    void clear();

    render_pass_handle pass;
    std::vector<draw_state> states;
    std::vector<binding_command> bindings;
    std::vector<std::byte> constants;
    std::vector<path_edge> edges;
    std::vector<draw_command> draws;
};

struct dispatch_command
{
    compute_pipeline_handle pipeline;
    binding_range bindings;
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};

class compute_command_buffer
{
public:
    void clear();

    compute_pass_handle pass;
    std::vector<binding_command> bindings;
    std::vector<std::byte> constants;
    std::vector<dispatch_command> dispatches;
};

constexpr scissor_rect intersect_scissors(scissor_rect a, scissor_rect b)
{
    const std::uint32_t left{std::max(a.x, b.x)};
    const std::uint32_t top{std::max(a.y, b.y)};
    const std::uint64_t right{std::min(std::uint64_t{a.x} + a.width, std::uint64_t{b.x} + b.width)};
    const std::uint64_t bottom{std::min(std::uint64_t{a.y} + a.height, std::uint64_t{b.y} + b.height)};
    if (left >= right || top >= bottom)
    {
        return {};
    }
    return scissor_rect{left, top, static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top)};
}

constants_command append_constants(std::vector<std::byte>& constants, std::span<const std::byte> data);
} // namespace nori::graphics
