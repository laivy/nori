#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <nori/graphics/buffer.hpp>
#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/sampler.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics
{
class compute_encoder
{
    friend class command_manager;

public:
    ~compute_encoder();

    compute_encoder(const compute_encoder&) = delete;
    compute_encoder(compute_encoder&&) = delete;
    compute_encoder& operator=(const compute_encoder&) = delete;
    compute_encoder& operator=(compute_encoder&&) = delete;

    void set_pipeline(compute_pipeline_handle pipeline);

    void set_constant_buffer(std::uint32_t binding_index, buffer_handle buffer, std::uint64_t offset = 0);
    void set_constant_buffer(std::uint32_t binding_index, frame_upload_buffer_view buffer);
    void set_constant_buffer(std::uint32_t binding_index, std::span<const std::byte> data);
    void set_buffer(std::uint32_t binding_index, buffer_handle buffer);
    void set_texture(std::uint32_t binding_index, texture_handle texture);
    void set_sampler(std::uint32_t binding_index, sampler_handle sampler);

    void dispatch(std::uint32_t x, std::uint32_t y = 1, std::uint32_t z = 1);

private:
    class impl;

    compute_encoder();

    std::unique_ptr<impl> impl_;
};
} // namespace nori::graphics
