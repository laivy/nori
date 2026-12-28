#include <cassert>
#include <utility>

#include "compute_encoder_internal.hpp"

namespace nori::graphics
{
void compute_encoder::impl::begin_encode(compute_command_buffer* target)
{
    buffer = target;
    pipeline = {};
    bindings.clear();
}

compute_command_buffer* compute_encoder::impl::end_encode()
{
    assert(buffer);
    return std::exchange(buffer, nullptr);
}

compute_encoder::~compute_encoder() = default;

void compute_encoder::set_pipeline(compute_pipeline_handle pipeline)
{
    impl_->pipeline = pipeline;
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    impl_->bindings.set(binding_index, constant_buffer_command{buffer, offset});
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer)
{
    impl_->bindings.set(binding_index, constant_buffer_command{buffer.buffer, buffer.offset});
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    impl_->bindings.set(binding_index, append_constants(impl_->buffer->constants, data));
}

void compute_encoder::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    impl_->bindings.set(binding_index, buffer);
}

void compute_encoder::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    impl_->bindings.set(binding_index, texture);
}

void compute_encoder::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    impl_->bindings.set(binding_index, sampler);
}

void compute_encoder::dispatch(std::uint32_t x, std::uint32_t y, std::uint32_t z)
{
    impl_->buffer->dispatches.push_back({impl_->pipeline, impl_->bindings.record(impl_->buffer->bindings), x, y, z});
}

compute_encoder::compute_encoder() :
    impl_{std::make_unique<impl>()}
{
}
} // namespace nori::graphics
