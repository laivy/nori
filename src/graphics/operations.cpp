#include <array>
#include <expected>
#include <memory>
#include <utility>

#include <nori/graphics/operations.hpp>
#include <nori/graphics/win32.hpp>
#include <nori/resource/binary.hpp>
#include <nori/resource/operations.hpp>

#include "command_manager.hpp"
#include "context.hpp"
#include "text/manager.hpp"

namespace
{
std::unique_ptr<nori::graphics::context> instance;

template <typename UniqueHandle, typename Handle>
nori::graphics::result<UniqueHandle> to_unique(nori::graphics::result<Handle> res)
{
    if (!res)
    {
        return std::unexpected{res.error()};
    }
    return UniqueHandle{*res, {}};
}
} // namespace

namespace nori::graphics::detail
{
void texture_deleter::operator()(texture_handle handle) const
{
    destroy(handle);
}

void buffer_deleter::operator()(buffer_handle handle) const
{
    destroy(handle);
}

void sampler_deleter::operator()(sampler_handle handle) const
{
    destroy(handle);
}

void swap_chain_deleter::operator()(swap_chain_handle handle) const
{
    destroy(handle);
}

void shader_deleter::operator()(shader_handle handle) const
{
    destroy(handle);
}

void render_pipeline_deleter::operator()(render_pipeline_handle handle) const
{
    destroy(handle);
}

void compute_pipeline_deleter::operator()(compute_pipeline_handle handle) const
{
    destroy(handle);
}

void readback_deleter::operator()(readback_handle handle) const
{
    destroy(handle);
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
    return ctx()->begin_render_pass(desc);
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
    return ctx()->begin_compute_pass();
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
    return ctx()->submit();
}

bool poll(std::uint64_t fence_value)
{
    return ctx()->poll(fence_value);
}

bool wait(std::uint64_t fence_value)
{
    return ctx()->wait(fence_value);
}

result<unique_swap_chain_handle> create_swap_chain(swap_chain_desc desc)
{
    return to_unique<unique_swap_chain_handle>(ctx()->create_swap_chain(desc));
}

void destroy(swap_chain_handle handle)
{
    ctx()->destroy(handle);
}

texture_handle back_buffer(swap_chain_handle handle)
{
    return ctx()->back_buffer(handle);
}

result<void> resize(swap_chain_handle handle, std::uint32_t width, std::uint32_t height)
{
    return ctx()->resize_swap_chain(handle, width, height);
}

bool present(swap_chain_handle handle)
{
    return ctx()->present(handle);
}

result<unique_texture_handle> create_texture(texture_desc desc)
{
    return to_unique<unique_texture_handle>(ctx()->create_texture(desc));
}

result<unique_texture_handle> create_texture(nori::resource::image_view image)
{
    return to_unique<unique_texture_handle>(ctx()->create_texture(image));
}

void destroy(texture_handle handle)
{
    ctx()->destroy(handle);
}

result<void> update(texture_handle handle, texture_region region, texture_data data)
{
    return ctx()->update_texture(handle, region, data);
}

result<unique_buffer_handle> create_buffer(buffer_desc desc, std::span<const std::byte> initial_data)
{
    return to_unique<unique_buffer_handle>(ctx()->create_buffer(desc, initial_data));
}

void destroy(buffer_handle handle)
{
    ctx()->destroy(handle);
}

result<void> update(buffer_handle handle, std::uint64_t offset, std::span<const std::byte> data)
{
    return ctx()->update_buffer(handle, offset, data);
}

result<frame_upload_buffer_view> create_frame_upload_buffer(buffer_usage usage, std::span<const std::byte> data)
{
    return ctx()->create_frame_upload_buffer(usage, data);
}

unique_shader_handle create_shader(std::span<const std::byte> bytecode)
{
    return unique_shader_handle{ctx()->create_shader(bytecode), {}};
}

void destroy(shader_handle handle)
{
    ctx()->destroy(handle);
}

unique_render_pipeline_handle create_render_pipeline(const render_pipeline_desc& desc)
{
    return unique_render_pipeline_handle{ctx()->create_render_pipeline(desc), {}};
}

void destroy(render_pipeline_handle handle)
{
    ctx()->destroy(handle);
}

unique_compute_pipeline_handle create_compute_pipeline(const compute_pipeline_desc& desc)
{
    return unique_compute_pipeline_handle{ctx()->create_compute_pipeline(desc), {}};
}

void destroy(compute_pipeline_handle handle)
{
    ctx()->destroy(handle);
}

unique_sampler_handle create_sampler(sampler_desc desc)
{
    return unique_sampler_handle{ctx()->create_sampler(desc), {}};
}

void destroy(sampler_handle handle)
{
    ctx()->destroy(handle);
}

result<void> copy(buffer_handle source, std::uint64_t source_offset, buffer_handle destination, std::uint64_t destination_offset, std::uint64_t size)
{
    return ctx()->copy_buffer(source, source_offset, destination, destination_offset, size);
}

result<void> copy(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region)
{
    return ctx()->copy_texture(source, source_region, destination, destination_region);
}

result<void> blit(texture_handle source, texture_region source_region, texture_handle destination, texture_region destination_region, blit_filter filter)
{
    return ctx()->blit_texture(source, source_region, destination, destination_region, filter);
}

result<void> resolve(texture_handle source, texture_handle destination)
{
    return ctx()->resolve_texture(source, destination);
}

result<void> generate_mips(texture_handle texture)
{
    return ctx()->generate_mips(texture);
}

result<unique_readback_handle> readback(texture_handle texture, texture_region region)
{
    return to_unique<unique_readback_handle>(ctx()->read_texture(texture, region));
}

void destroy(readback_handle handle)
{
    ctx()->destroy(handle);
}

readback_result poll(readback_handle handle)
{
    return ctx()->poll(handle);
}
} // namespace nori::graphics

namespace nori::graphics::text::detail
{
void font_deleter::operator()(font_handle handle) const
{
    destroy(handle);
}

void layout_deleter::operator()(layout_handle handle) const
{
    destroy(handle);
}
} // namespace nori::graphics::text::detail

namespace nori::graphics::text
{
result<unique_font_handle> create_font(font_desc desc)
{
    return to_unique<unique_font_handle>(ctx()->texts()->create_font(desc));
}

result<unique_font_handle> create_font(nori::resource::handle source, std::uint32_t face_index)
{
    const auto binary{nori::resource::get<nori::resource::binary_view>(source)};
    if (!binary)
    {
        const error_code error{
            binary.error() == nori::resource::error_code::type_mismatch ?
                error_code::invalid_argument :
                error_code::resource_creation_failed
        };
        return std::unexpected{error};
    }

    return create_font(font_desc{binary->data, face_index});
}

void destroy(font_handle handle)
{
    ctx()->texts()->destroy(handle);
}

result<unique_layout_handle> create_layout(layout_desc desc, std::string_view utf8)
{
    const std::array<item, 1> items{span{utf8, {}}};
    return create_layout(desc, items);
}

result<unique_layout_handle> create_layout(layout_desc desc, std::span<const item> items)
{
    return to_unique<unique_layout_handle>(ctx()->texts()->create_layout(desc, items));
}

void destroy(layout_handle handle)
{
    ctx()->texts()->destroy(handle);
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
