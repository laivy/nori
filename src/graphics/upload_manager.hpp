#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include <directx/d3d12.h>

#include <nori/graphics/texture.hpp>

namespace nori::graphics::resource
{
class texture;
} // namespace nori::graphics::resource

namespace nori::graphics
{
class command_queue;
class resource_states;
struct texture_layout;

class upload_manager
{
public:
    struct params
    {
        ID3D12Device* device;
        command_queue* queue;
    };

    explicit upload_manager(params args);

    upload_manager(const upload_manager&) = delete;
    upload_manager(upload_manager&&) = delete;
    upload_manager& operator=(const upload_manager&) = delete;
    upload_manager& operator=(upload_manager&&) = delete;

    bool upload_buffer(ID3D12Resource* destination, std::uint64_t destination_offset, std::span<const std::byte> data, resource_states& states, D3D12_RESOURCE_STATES after_state);
    bool upload_texture(resource::texture& destination, texture_region region, texture_layout layout, texture_data source);

private:
    ID3D12Device* const device_;
    command_queue* const queue_;
};
} // namespace nori::graphics
