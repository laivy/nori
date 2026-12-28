#include <array>
#include <memory>
#include <utility>

#include <nori/graphics/operations.hpp>
#include <nori/graphics/win32.hpp>
#include <nori/resource/binary.hpp>
#include <nori/resource/image.hpp>
#include <nori/resource/operations.hpp>

#include "command_manager.hpp"
#include "command_queue.hpp"
#include "context.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/pipeline_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/swap_chain_manager.hpp"
#include "resource/texture_manager.hpp"
#include "text/font_registry.hpp"
#include "text/manager.hpp"
#include "transfer/manager.hpp"

namespace
{
std::unique_ptr<nori::graphics::context> instance;
} // namespace

namespace nori::graphics::detail
{
void swap_chain_deleter::operator()(swap_chain_handle handle) const
{
    owner->destroy(handle);
}

void texture_deleter::operator()(texture_handle handle) const
{
    owner->destroy(handle);
}

void buffer_deleter::operator()(buffer_handle handle) const
{
    owner->destroy(handle);
}

void shader_deleter::operator()(shader_handle handle) const
{
    owner->destroy(handle);
}

void render_pipeline_deleter::operator()(render_pipeline_handle handle) const
{
    owner->destroy(handle);
}

void compute_pipeline_deleter::operator()(compute_pipeline_handle handle) const
{
    owner->destroy(handle);
}

void sampler_deleter::operator()(sampler_handle handle) const
{
    owner->destroy(handle);
}

void readback_deleter::operator()(readback_handle handle) const
{
    owner->destroy(handle);
}
} // namespace nori::graphics::detail

namespace nori::graphics
{
context* ctx()
{
    return instance.get();
}

bool initialize()
{
    std::unique_ptr<context> created{context::create()};
    if (!created)
    {
        return false;
    }
    instance = std::move(created);
    return true;
}

void shutdown()
{
    instance.reset();
}

bool begin_frame()
{
    return ctx()->begin_frame();
}

result<std::uint64_t> end_frame()
{
    return ctx()->end_frame();
}

render_pass_handle begin_render_pass(const render_pass_desc& desc)
{
    return ctx()->commands()->begin_render_pass(desc);
}

bool end_render_pass(render_pass_handle handle)
{
    return ctx()->end_render_pass(handle);
}

render_encoder* begin_encode(render_pass_handle handle)
{
    return ctx()->commands()->begin_encode(handle);
}

void end_encode(render_encoder* encoder)
{
    ctx()->commands()->end_encode(encoder);
}

compute_pass_handle begin_compute_pass()
{
    return ctx()->commands()->begin_compute_pass();
}

bool end_compute_pass(compute_pass_handle handle)
{
    return ctx()->end_compute_pass(handle);
}

compute_encoder* begin_encode(compute_pass_handle handle)
{
    return ctx()->commands()->begin_encode(handle);
}

void end_encode(compute_encoder* encoder)
{
    ctx()->commands()->end_encode(encoder);
}

result<std::uint64_t> submit()
{
    return ctx()->queue()->submit();
}

bool poll(std::uint64_t fence_value)
{
    return ctx()->queue()->poll(fence_value);
}

bool wait(std::uint64_t fence_value)
{
    return ctx()->queue()->wait(fence_value);
}

unique_swap_chain_handle create_swap_chain(swap_chain_desc desc)
{
    return ctx()->swap_chains()->create(desc);
}

texture_handle back_buffer(swap_chain_handle handle)
{
    return ctx()->swap_chains()->back_buffer(handle);
}

result<void> resize(swap_chain_handle handle, std::uint32_t width, std::uint32_t height)
{
    return ctx()->swap_chains()->resize(handle, width, height);
}

bool present(swap_chain_handle handle)
{
    return ctx()->present(handle);
}

unique_texture_handle create_texture(texture_desc desc)
{
    return ctx()->textures()->create(desc).value_or(unique_texture_handle{});
}

unique_texture_handle create_texture(nori::resource::image_view image)
{
    return ctx()->textures()->create(image);
}

result<void> update(texture_handle handle, texture_region region, texture_data data)
{
    return ctx()->textures()->update(handle, region, data);
}

result<void> copy(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region)
{
    return ctx()->transfers()->copy_texture(source, source_region, destination, destination_region);
}

result<void> blit(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region, blit_filter filter)
{
    return ctx()->transfers()->blit_texture(source, source_region, destination, destination_region, filter);
}

result<void> resolve(texture_handle source, texture_handle destination)
{
    return ctx()->transfers()->resolve_texture(source, destination);
}

result<void> generate_mips(texture_handle texture)
{
    return ctx()->transfers()->generate_mips(texture);
}

unique_buffer_handle create_buffer(buffer_desc desc, std::span<const std::byte> initial_data)
{
    return ctx()->buffers()->create(desc, initial_data).value_or(unique_buffer_handle{});
}

result<void> update(buffer_handle handle, std::uint64_t offset, std::span<const std::byte> data)
{
    return ctx()->buffers()->update(handle, offset, data);
}

result<void> copy(buffer_handle source, std::uint64_t source_offset, buffer_handle destination, std::uint64_t destination_offset, std::uint64_t size)
{
    return ctx()->transfers()->copy_buffer(source, source_offset, destination, destination_offset, size);
}

result<frame_upload_buffer_view> create_frame_upload_buffer(buffer_usage usage, std::span<const std::byte> data)
{
    return ctx()->buffers()->create_frame_upload_buffer(usage, data);
}

unique_shader_handle create_shader(std::span<const std::byte> bytecode)
{
    return ctx()->pipelines()->create_shader(bytecode);
}

unique_render_pipeline_handle create_render_pipeline(const render_pipeline_desc& desc)
{
    return ctx()->pipelines()->create_pipeline(desc);
}

unique_compute_pipeline_handle create_compute_pipeline(const compute_pipeline_desc& desc)
{
    return ctx()->pipelines()->create_pipeline(desc);
}

unique_sampler_handle create_sampler(sampler_desc desc)
{
    return ctx()->samplers()->create(desc);
}

unique_readback_handle readback(texture_handle texture, texture_region region)
{
    return ctx()->transfers()->read_texture(texture, region);
}

readback_result poll(readback_handle handle)
{
    return ctx()->transfers()->poll(handle);
}
} // namespace nori::graphics

namespace nori::graphics::text::detail
{
void font_deleter::operator()(font_handle handle) const
{
    owner->destroy(handle);
}

void layout_deleter::operator()(layout_handle handle) const
{
    owner->destroy(handle);
}
} // namespace nori::graphics::text::detail

namespace nori::graphics::text
{
unique_font_handle create_font(font_desc desc)
{
    return ctx()->texts()->create_font(desc);
}

unique_font_handle create_font(nori::resource::handle source, std::uint32_t face_index)
{
    const auto binary{nori::resource::get<nori::resource::binary_view>(source)};
    if (!binary)
    {
        return {};
    }

    return create_font(font_desc{binary->data, face_index});
}

unique_layout_handle create_layout(layout_desc desc, std::string_view utf8)
{
    const std::array<item, 1> items{span{utf8, {}}};
    return create_layout(desc, items);
}

unique_layout_handle create_layout(layout_desc desc, std::span<const item> items)
{
    return ctx()->texts()->create_layout(desc, items);
}

result<void> update(layout_handle handle, std::string_view utf8)
{
    const std::array<item, 1> items{span{utf8, {}}};
    return update(handle, items);
}

result<void> update(layout_handle handle, layout_desc desc, std::string_view utf8)
{
    const std::array<item, 1> items{span{utf8, {}}};
    return update(handle, desc, items);
}

result<void> update(layout_handle handle, std::span<const item> items)
{
    return ctx()->texts()->update(handle, items);
}

result<void> update(layout_handle handle, layout_desc desc, std::span<const item> items)
{
    return ctx()->texts()->update(handle, desc, items);
}

layout_metrics metrics(layout_handle handle)
{
    return ctx()->texts()->metrics(handle);
}
} // namespace nori::graphics::text
