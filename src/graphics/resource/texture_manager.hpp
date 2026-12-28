#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include <directx/d3d12.h>
#include <wrl/client.h>

#include <nori/core/slot_map.hpp>
#include <nori/graphics/error_code.hpp>
#include <nori/graphics/texture.hpp>
#include <nori/resource/image.hpp>

#include "descriptor_allocator.hpp"
#include "resource_states.hpp"

namespace nori::graphics
{
class command_queue;
class upload_manager;
} // namespace nori::graphics

namespace nori::graphics::resource
{
struct texture_srv
{
    D3D12_GPU_DESCRIPTOR_HANDLE descriptor;
    std::uint32_t subresource;
};

class texture
{
public:
    bool contains(texture_region region) const;
    bool contains_copy_region(texture_region region) const;

    texture_srv srv(std::optional<std::uint16_t> mip_level = std::nullopt) const;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv(std::uint16_t mip_level = 0) const;

    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    unique_descriptor_handle output_handle;
    unique_descriptor_handle srv_handle;
    unique_descriptor_handle uav_handle;
    std::vector<unique_descriptor_handle> mip_output_handles;
    std::vector<unique_descriptor_handle> mip_srv_handles;
    texture_format format;
    texture_usage usage;
    resource_states states;
    std::uint32_t width;
    std::uint32_t height;
    std::uint16_t mip_levels;
    std::uint32_t sample_count;
};

class texture_manager
{
public:
    struct params
    {
        ID3D12Device* device;
        descriptor_allocator* descriptors;
        command_queue* queue;
        upload_manager* uploads;
    };

    explicit texture_manager(params args);

    texture_manager(const texture_manager&) = delete;
    texture_manager(texture_manager&&) = delete;
    texture_manager& operator=(const texture_manager&) = delete;
    texture_manager& operator=(texture_manager&&) = delete;

    result<unique_texture_handle> create(texture_desc desc);
    unique_texture_handle create(nori::resource::image_view image);
    void destroy(texture_handle handle);
    result<void> update(texture_handle handle, texture_region region, texture_data data);
    texture& at(texture_handle handle);

    unique_texture_handle create_back_buffer(Microsoft::WRL::ComPtr<ID3D12Resource> back_buffer);
    void release_back_buffer(unique_texture_handle handle);

private:
    ID3D12Device* const device_;
    descriptor_allocator* const descriptors_;
    command_queue* const queue_;
    upload_manager* const uploads_;
    core::slot_map<texture_handle, texture> textures_;
};
} // namespace nori::graphics::resource
