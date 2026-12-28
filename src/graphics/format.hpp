#pragma once
#include <algorithm>
#include <cstddef>

#include <directx/d3d12.h>

#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics
{
struct texture_layout
{
    std::uint32_t row_size;
    std::uint32_t row_count;
    std::size_t size;
};

struct texture_copy_footprint
{
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT placement;
    std::uint64_t size;
};

DXGI_FORMAT to_dxgi_format(texture_format format);
DXGI_FORMAT to_dxgi_format(input_element_format format);
DXGI_FORMAT to_resource_dxgi_format(texture_format format);
DXGI_FORMAT to_srv_dxgi_format(texture_format format);

bool is_depth_format(texture_format format);
bool has_stencil(texture_format format);
bool is_block_compressed(texture_format format);

D3D12_BOX make_copy_box(texture_format format, texture_region region);
texture_copy_footprint compute_copy_footprint(ID3D12Device* device, texture_format format, std::uint32_t width, std::uint32_t height);
texture_layout compute_texture_layout(texture_format format, std::uint32_t width, std::uint32_t height);

constexpr std::uint32_t mip_extent(std::uint32_t extent, std::uint32_t mip)
{
    return std::max(1u, extent >> mip);
}

inline constexpr std::size_t texture_format_count{static_cast<std::size_t>(texture_format::bc7_unorm_srgb) + 1};
} // namespace nori::graphics
