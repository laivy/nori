#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include <wrl/client.h>

#include <nori/core/slot_map.hpp>
#include <nori/graphics/buffer.hpp>
#include <nori/graphics/error_code.hpp>
#include <nori/graphics/text.hpp>

#include "text/layout.hpp"
#include "text/pipeline_cache.hpp"

struct IDWriteFactory5;

namespace nori::graphics::resource
{
class buffer_manager;
class pipeline_manager;
class sampler_manager;
class texture_manager;
struct render_target_signature;
} // namespace nori::graphics::resource

namespace nori::graphics::text
{
class font_registry;
class glyph_atlas;

class manager
{
public:
    struct params
    {
        resource::buffer_manager* buffers;
        resource::texture_manager* textures;
        resource::sampler_manager* samplers;
        resource::pipeline_manager* pipelines;
    };

    ~manager();

    manager(const manager&) = delete;
    manager(manager&&) = delete;
    manager& operator=(const manager&) = delete;
    manager& operator=(manager&&) = delete;

    static std::unique_ptr<manager> create(params args);

    result<font_handle> create_font(font_desc desc);
    void destroy(font_handle handle);

    result<layout_handle> create_layout(layout_desc desc, std::span<const item> items);
    void destroy(layout_handle handle);
    result<void> update(layout_handle handle, std::span<const item> items);
    result<void> update(layout_handle handle, layout_desc desc, std::span<const item> items);

    std::optional<render_state> prepare_render_state(const resource::render_target_signature& target, shader_handle vertex_shader = {}, shader_handle pixel_shader = {});
    void invalidate(shader_handle shader);

    const layout& at(layout_handle handle) const;
    layout_metrics metrics(layout_handle handle) const;

private:
    manager(params args, Microsoft::WRL::ComPtr<IDWriteFactory5> factory, std::unique_ptr<font_registry> fonts, std::unique_ptr<pipeline_cache> cached_pipelines);

    result<layout> build(layout_desc desc, std::span<const item> items);
    result<buffer_handle> create_vertex_buffer(std::span<const vertex> vertices);
    void release_layout(const layout& entry);

    resource::buffer_manager* const buffers_;
    Microsoft::WRL::ComPtr<IDWriteFactory5> factory_;
    std::unique_ptr<font_registry> fonts_;
    std::unique_ptr<glyph_atlas> atlas_;
    core::slot_map<layout_handle, layout> layouts_;
    std::unique_ptr<pipeline_cache> pipeline_cache_;
};
} // namespace nori::graphics::text
