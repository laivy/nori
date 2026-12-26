#pragma once
#include <vector>

#include <nori/graphics/compute_encoder.hpp>

#include "command_buffer.hpp"

namespace nori::graphics
{
class compute_encoder::impl
{
public:
    impl();

    void begin_encode(compute_command_buffer* buffer);
    compute_command_buffer* end_encode();

    void set_pipeline(compute_pipeline_handle pipeline);
    void set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset);
    void set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data);
    void set_buffer(std::uint32_t binding_index, buffer_handle buffer);
    void set_texture(std::uint32_t binding_index, texture_handle texture);
    void set_sampler(std::uint32_t binding_index, sampler_handle sampler);

    void dispatch(std::uint32_t x, std::uint32_t y, std::uint32_t z);

private:
    void set_binding(std::uint32_t binding_index, binding_command binding);

    compute_command_buffer* buffer_;
    compute_pipeline_handle pipeline_;
    std::vector<binding_command> bindings_;
    std::size_t binding_offset_;
    bool dirty_;
};
} // namespace nori::graphics
