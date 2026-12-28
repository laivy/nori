#pragma once
#include <cstdint>
#include <variant>
#include <vector>

#include <nori/graphics/buffer.hpp>
#include <nori/graphics/error_code.hpp>
#include <nori/graphics/rect.hpp>
#include <nori/graphics/text.hpp>
#include <nori/graphics/texture.hpp>

#include "text/page_refs.hpp"

struct IDWriteTextLayout;

namespace nori::graphics::text
{
class glyph_atlas;

struct vertex
{
    math::vec2 position;
    math::vec2 uv;
    math::vec4 color;
    math::vec4 outline_color;
    std::uint32_t mode;
    float cluster;
    math::vec2 pivot;
};

struct rect_batch
{
    std::uint32_t first_rect;
    std::uint32_t rect_count;
};

struct textured_batch
{
    enum class content_type : std::uint32_t
    {
        glyph,
        image
    };

    texture_handle texture;
    content_type content;
    std::uint32_t first_vertex;
    std::uint32_t vertex_count;
    bool has_outline;
};

using batch = std::variant<rect_batch, textured_batch>;

struct layout
{
    layout_desc desc;
    layout_metrics measured;
    std::vector<batch> batches;
    unique_buffer_handle vertices;
    std::vector<rect_draw_desc> rectangles;
    page_refs atlas_pages;
};

result<std::vector<vertex>> build_layout(IDWriteTextLayout* dwrite_layout, glyph_atlas* atlas, layout& output);
} // namespace nori::graphics::text
