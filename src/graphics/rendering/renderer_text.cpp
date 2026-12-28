#include <algorithm>
#include <array>
#include <cassert>

#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "text/manager.hpp"

namespace
{
constexpr std::size_t constants_slot{0};
constexpr std::size_t texture_slot{1};
constexpr std::size_t sampler_slot{2};
constexpr std::size_t effect_slot{3};

struct text_constants
{
    nori::math::vec2 target_size;
    nori::math::vec2 offset;
    nori::math::vec4 color;
    nori::math::vec2 layout_size;
    std::uint32_t outline_pass;
    float padding;
};

constexpr bool is_glyph(const nori::graphics::text::textured_batch& batch)
{
    return batch.content == nori::graphics::text::textured_batch::content_type::glyph;
}

constexpr bool is_glyph(const nori::graphics::text::batch& entry)
{
    const auto batch{std::get_if<nori::graphics::text::textured_batch>(&entry)};
    return batch && is_glyph(*batch);
}

constexpr bool has_outline_batch(const nori::graphics::text::batch& entry)
{
    const auto batch{std::get_if<nori::graphics::text::textured_batch>(&entry)};
    return batch && batch->has_outline;
}
} // namespace

namespace nori::graphics::rendering
{
struct renderer::text_draw_state
{
    std::array<binding_command, 4> bindings;
    command_draw_state draw;
    render_pipeline_handle default_pipeline;
    render_pipeline_handle effect_pipeline;
};

bool renderer::prepare_text_pipeline(const text_draw_command& desc, std::span<const std::byte> recorded_constants, bool use_effect, text_draw_state& state)
{
    render_pipeline_handle& pipeline{use_effect ? state.effect_pipeline : state.default_pipeline};
    if (!pipeline)
    {
        const resource::render_target_signature& target{active_pass_->target_info.signature};
        const std::optional<text::render_state> prepared{use_effect ? texts_->prepare_render_state(target, desc.vertex_shader, desc.pixel_shader) : texts_->prepare_render_state(target)};
        if (!prepared)
        {
            return false;
        }
        if (use_effect)
        {
            constexpr std::array<std::byte, 16> empty_constants{};
            const std::span<const std::byte> effect_bytes{desc.constants.size == 0 ? std::span<const std::byte>{empty_constants} : recorded_constants.subspan(desc.constants.offset, desc.constants.size)};
            const result<frame_upload_buffer_view> uploaded{buffers_->create_frame_upload_buffer(buffer_usage::constant, effect_bytes)};
            if (!uploaded)
            {
                return false;
            }
            state.bindings[effect_slot] = constant_buffer_command{uploaded->buffer, uploaded->offset};
            state.draw.bindings[effect_slot].dirty = true;
        }
        pipeline = prepared->pipeline;
        state.bindings[sampler_slot] = prepared->sampler;
        state.draw.bindings[sampler_slot].dirty = true;
    }
    state.draw.pipeline = pipeline;
    return true;
}

bool renderer::render_text(const text_draw_command& desc, std::span<const std::byte> recorded_constants)
{
    assert(active_pass_);

    const text::layout& layout{texts_->at(desc.layout)};

    if (layout.batches.empty())
    {
        return true;
    }

    text_constants constants{
        .target_size = active_pass_->target_info.size,
        .offset = desc.position,
        .color = desc.color,
        .layout_size = {layout.measured.width, layout.measured.height},
    };
    const std::span<const std::byte> constant_bytes{std::as_bytes(std::span{&constants, 1})};

    text_draw_state state{
        .bindings = {
            constants_command{.size = constant_bytes.size()},
            texture_handle{},
            sampler_handle{},
            std::monostate{},
        },
        .draw = {.vertex_buffer = vertex_buffer_command{layout.vertices.get(), sizeof(text::vertex), 0}, .constants = constant_bytes}
    };
    std::array<binding_state, 4> binding_states{};
    for (std::size_t i{0}; i < binding_states.size(); ++i)
    {
        binding_states[i] = binding_state{.command = &state.bindings[i], .dirty = true};
    }
    state.draw.bindings = binding_states;

    for (std::size_t first{0}; first < layout.batches.size();)
    {
        if (const auto batch{std::get_if<text::rect_batch>(&layout.batches[first])})
        {
            if (!render_rectangles(std::span{layout.rectangles}.subspan(batch->first_rect, batch->rect_count), desc.position, desc.color))
            {
                return false;
            }
            ++first;
            continue;
        }

        const bool glyphs{is_glyph(layout.batches[first])};
        const bool use_effect{glyphs && (desc.vertex_shader || desc.pixel_shader)};
        if (!prepare_text_pipeline(desc, recorded_constants, use_effect, state))
        {
            return false;
        }

        std::size_t last{first + 1};
        if (glyphs)
        {
            while (last < layout.batches.size() && is_glyph(layout.batches[last]))
            {
                ++last;
            }
        }
        const std::span<const text::batch> group{std::span{layout.batches}.subspan(first, last - first)};
        const bool has_outline{glyphs && std::ranges::any_of(group, has_outline_batch)};
        const std::size_t layer_count{has_outline ? 2uz : 1uz};
        for (std::size_t layer{layer_count}; layer > 0; --layer)
        {
            constants.outline_pass = static_cast<std::uint32_t>(layer - 1);
            state.draw.bindings[constants_slot].dirty = true;

            for (const auto& entry : group)
            {
                const auto& batch{std::get<text::textured_batch>(entry)};
                state.bindings[texture_slot] = batch.texture;
                state.draw.bindings[texture_slot].dirty = true;
                if (!render_draw(state.draw, {batch.vertex_count, 1, batch.first_vertex, 0}))
                {
                    return false;
                }
            }
        }
        first = last;
    }

    return true;
}
} // namespace nori::graphics::rendering
