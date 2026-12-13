#pragma once
#include <directx/d3d12.h>

#include <nori/graphics/pipeline.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics
{
DXGI_FORMAT to_dxgi_format(texture_format format);
DXGI_FORMAT to_resource_dxgi_format(texture_format format);
DXGI_FORMAT to_srv_dxgi_format(texture_format format);
bool is_depth_format(texture_format format);
bool has_stencil(texture_format format);
bool is_block_compressed(texture_format format);
D3D12_BOX make_copy_box(texture_format format, texture_region region);
std::uint32_t bytes_per_pixel(texture_format format);

DXGI_FORMAT to_dxgi_format(input_element_format format);
} // namespace nori::graphics
