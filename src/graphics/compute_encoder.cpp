#include <cassert>
#include <utility>

#include "compute_encoder_internal.hpp"

namespace nori::graphics
{
compute_encoder::impl::impl() :
    buffer_{},
    pipeline_{},
    binding_offset_{},
    dirty_{true}
{
}

void compute_encoder::impl::begin_encode(compute_command_buffer* buffer)
{
    buffer_ = buffer;
    pipeline_ = {};
    bindings_.clear();
    dirty_ = true;
}

compute_command_buffer* compute_encoder::impl::end_encode()
{
    assert(buffer_);
    return std::exchange(buffer_, nullptr);
}

void compute_encoder::impl::set_pipeline(compute_pipeline_handle pipeline)
{
    pipeline_ = pipeline;
}

void compute_encoder::impl::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    set_binding(binding_index, constant_buffer_command{buffer, offset});
}

void compute_encoder::impl::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    set_binding(binding_index, append_constants(buffer_->constants, data));
}

void compute_encoder::impl::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    set_binding(binding_index, buffer);
}

void compute_encoder::impl::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    set_binding(binding_index, texture);
}

void compute_encoder::impl::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    set_binding(binding_index, sampler);
}

void compute_encoder::impl::dispatch(std::uint32_t x, std::uint32_t y, std::uint32_t z)
{
    if (dirty_)
    {
        binding_offset_ = buffer_->bindings.size();
        buffer_->bindings.append_range(bindings_);
        dirty_ = false;
    }
    buffer_->dispatches.push_back({pipeline_, binding_offset_, bindings_.size(), x, y, z});
}

void compute_encoder::impl::set_binding(std::uint32_t binding_index, binding_command binding)
{
    assign_binding(bindings_, binding_index, std::move(binding));
    dirty_ = true;
}

compute_encoder::~compute_encoder() = default;

void compute_encoder::set_pipeline(compute_pipeline_handle pipeline)
{
    impl_->set_pipeline(pipeline);
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset)
{
    impl_->set_constant_buffer(binding_index, buffer, offset);
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer)
{
    impl_->set_constant_buffer(binding_index, buffer.buffer, buffer.offset);
}

void compute_encoder::set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data)
{
    impl_->set_constant_buffer(binding_index, data);
}

void compute_encoder::set_buffer(std::uint32_t binding_index, buffer_handle buffer)
{
    impl_->set_buffer(binding_index, buffer);
}

void compute_encoder::set_texture(std::uint32_t binding_index, texture_handle texture)
{
    impl_->set_texture(binding_index, texture);
}

void compute_encoder::set_sampler(std::uint32_t binding_index, sampler_handle sampler)
{
    impl_->set_sampler(binding_index, sampler);
}

void compute_encoder::dispatch(std::uint32_t x, std::uint32_t y, std::uint32_t z)
{
    impl_->dispatch(x, y, z);
}

compute_encoder::compute_encoder() :
    impl_{std::make_unique<impl>()}
{
}
} // namespace nori::graphics
