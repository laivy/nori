#include <algorithm>
#include <bit>
#include <cstddef>
#include <optional>
#include <utility>

#include <directx/d3dx12.h>

#include "command_queue.hpp"
#include "format.hpp"
#include "resource/texture_manager.hpp"
#include "resource_states.hpp"
#include "upload_manager.hpp"

namespace
{
constexpr std::optional<nori::graphics::texture_format> to_texture_format(nori::resource::image_format format)
{
    switch (format)
    {
    case nori::resource::image_format::rgba8_unorm:
    {
        return nori::graphics::texture_format::rgba8_unorm;
    }
    case nori::resource::image_format::bc5_unorm:
    {
        return nori::graphics::texture_format::bc5_unorm;
    }
    case nori::resource::image_format::bc7_unorm:
    {
        return nori::graphics::texture_format::bc7_unorm;
    }
    case nori::resource::image_format::bc7_unorm_srgb:
    {
        return nori::graphics::texture_format::bc7_unorm_srgb;
    }
    default:
        return std::nullopt;
    }
}

nori::graphics::result<void> validate_uav_support(ID3D12Device* device, const nori::graphics::texture_desc& desc)
{
    if (nori::graphics::is_depth_format(desc.format) ||
        (desc.usage & nori::graphics::texture_usage::depth_stencil) != nori::graphics::texture_usage::none ||
        nori::graphics::is_block_compressed(desc.format) ||
        desc.sample_count != 1)
    {
        return std::unexpected{nori::graphics::error_code::unsupported};
    }
    D3D12_FEATURE_DATA_FORMAT_SUPPORT support{.Format = nori::graphics::to_dxgi_format(desc.format)};
    if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &support, sizeof(support))))
    {
        return std::unexpected{nori::graphics::error_code::unsupported};
    }
    if (!(support.Support1 & D3D12_FORMAT_SUPPORT1_TYPED_UNORDERED_ACCESS_VIEW) || !(support.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE))
    {
        return std::unexpected{nori::graphics::error_code::unsupported};
    }
    return {};
}

D3D12_RESOURCE_FLAGS make_resource_flags(nori::graphics::texture_usage usage)
{
    D3D12_RESOURCE_FLAGS flags{D3D12_RESOURCE_FLAG_NONE};
    if ((usage & nori::graphics::texture_usage::render_target) != nori::graphics::texture_usage::none)
    {
        flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    }
    if ((usage & nori::graphics::texture_usage::depth_stencil) != nori::graphics::texture_usage::none)
    {
        flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    }
    if ((usage & nori::graphics::texture_usage::unordered_access) != nori::graphics::texture_usage::none)
    {
        flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    }
    return flags;
}

Microsoft::WRL::ComPtr<ID3D12Resource> create_texture_resource(ID3D12Device* device, const nori::graphics::texture_desc& desc, D3D12_RESOURCE_STATES initial_state)
{
    const bool is_render_target{(desc.usage & nori::graphics::texture_usage::render_target) != nori::graphics::texture_usage::none};
    const bool is_depth_stencil{(desc.usage & nori::graphics::texture_usage::depth_stencil) != nori::graphics::texture_usage::none};
    const DXGI_FORMAT resource_format{nori::graphics::to_resource_dxgi_format(desc.format)};
    const CD3DX12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_DEFAULT};
    const CD3DX12_RESOURCE_DESC resource_desc{CD3DX12_RESOURCE_DESC::Tex2D(resource_format, desc.width, desc.height, 1, desc.mip_levels, desc.sample_count, 0, make_resource_flags(desc.usage))};
    D3D12_CLEAR_VALUE clear{};
    const D3D12_CLEAR_VALUE* optimized_clear{};
    if (is_render_target)
    {
        if (desc.clear)
        {
            clear.Format = resource_format;
            clear.Color[0] = desc.clear->color.x;
            clear.Color[1] = desc.clear->color.y;
            clear.Color[2] = desc.clear->color.z;
            clear.Color[3] = desc.clear->color.w;
            optimized_clear = &clear;
        }
    }
    else if (is_depth_stencil)
    {
        clear.Format = nori::graphics::to_dxgi_format(desc.format);
        clear.DepthStencil = {
            .Depth = desc.clear ? desc.clear->depth : 1.0f,
            .Stencil = desc.clear ? desc.clear->stencil : std::uint8_t{0},
        };
        optimized_clear = &clear;
    }
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &resource_desc, initial_state, optimized_clear, IID_PPV_ARGS(&resource))))
    {
        return {};
    }
    return resource;
}

nori::graphics::result<void> create_output_views(ID3D12Device* device, nori::graphics::descriptor_allocator* descriptors, nori::graphics::resource::texture& tex)
{
    const bool is_render_target{(tex.usage & nori::graphics::texture_usage::render_target) != nori::graphics::texture_usage::none};
    const bool is_depth_stencil{(tex.usage & nori::graphics::texture_usage::depth_stencil) != nori::graphics::texture_usage::none};
    if (!is_render_target && !is_depth_stencil)
    {
        return {};
    }

    const bool depth{nori::graphics::is_depth_format(tex.format)};
    tex.output_handle = descriptors->allocate(depth ? D3D12_DESCRIPTOR_HEAP_TYPE_DSV : D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    if (tex.output_handle.cpu.ptr == 0)
    {
        return std::unexpected{nori::graphics::error_code::descriptor_allocation_failed};
    }

    if (is_render_target)
    {
        if (tex.mip_levels > 1)
        {
            tex.mip_output_handles.reserve(tex.mip_levels - 1);
            for (std::uint16_t mip{1}; mip < tex.mip_levels; ++mip)
            {
                const nori::graphics::descriptor_handle handle{descriptors->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)};
                if (handle.cpu.ptr == 0)
                {
                    return std::unexpected{nori::graphics::error_code::descriptor_allocation_failed};
                }
                tex.mip_output_handles.push_back(handle);
            }
        }
        device->CreateRenderTargetView(tex.resource.Get(), nullptr, tex.output_handle.cpu);
        for (std::uint16_t mip{1}; mip < tex.mip_levels; ++mip)
        {
            const D3D12_RENDER_TARGET_VIEW_DESC view{
                .Format = nori::graphics::to_dxgi_format(tex.format),
                .ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D,
                .Texture2D = {.MipSlice = mip}
            };
            device->CreateRenderTargetView(tex.resource.Get(), &view, tex.mip_output_handles[mip - 1].cpu);
        }
    }
    else
    {
        const D3D12_DEPTH_STENCIL_VIEW_DESC view{
            .Format = nori::graphics::to_dxgi_format(tex.format),
            .ViewDimension = tex.sample_count > 1 ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D
        };
        device->CreateDepthStencilView(tex.resource.Get(), &view, tex.output_handle.cpu);
    }
    return {};
}

nori::graphics::result<void> create_shader_views(ID3D12Device* device, nori::graphics::descriptor_allocator* descriptors, nori::graphics::resource::texture& tex)
{
    const bool is_shader_resource{(tex.usage & nori::graphics::texture_usage::shader_resource) != nori::graphics::texture_usage::none};
    if (is_shader_resource)
    {
        tex.srv_handle = descriptors->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        if (tex.srv_handle.cpu.ptr == 0)
        {
            return std::unexpected{nori::graphics::error_code::descriptor_allocation_failed};
        }
        const bool create_mip_srvs{tex.mip_levels > 1 && tex.sample_count == 1};
        if (create_mip_srvs)
        {
            tex.mip_srv_handles.reserve(tex.mip_levels);
            for (std::uint16_t mip{0}; mip < tex.mip_levels; ++mip)
            {
                const nori::graphics::descriptor_handle handle{descriptors->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)};
                if (handle.cpu.ptr == 0)
                {
                    return std::unexpected{nori::graphics::error_code::descriptor_allocation_failed};
                }
                tex.mip_srv_handles.push_back(handle);
            }
        }
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = nori::graphics::to_srv_dxgi_format(tex.format);
        srv.ViewDimension = tex.sample_count > 1 ? D3D12_SRV_DIMENSION_TEXTURE2DMS : D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        if (tex.sample_count == 1)
        {
            srv.Texture2D.MipLevels = tex.mip_levels;
        }
        device->CreateShaderResourceView(tex.resource.Get(), &srv, tex.srv_handle.cpu);
        if (create_mip_srvs)
        {
            for (std::uint16_t mip{0}; mip < tex.mip_levels; ++mip)
            {
                srv.Texture2D.MostDetailedMip = mip;
                srv.Texture2D.MipLevels = 1;
                device->CreateShaderResourceView(tex.resource.Get(), &srv, tex.mip_srv_handles[mip].cpu);
            }
        }
    }

    const bool has_unordered_access{(tex.usage & nori::graphics::texture_usage::unordered_access) != nori::graphics::texture_usage::none};
    if (has_unordered_access)
    {
        tex.uav_handle = descriptors->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        if (tex.uav_handle.cpu.ptr == 0)
        {
            return std::unexpected{nori::graphics::error_code::descriptor_allocation_failed};
        }
        const D3D12_UNORDERED_ACCESS_VIEW_DESC view{
            .Format = nori::graphics::to_resource_dxgi_format(tex.format),
            .ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D,
            .Texture2D = {.MipSlice = 0}
        };
        device->CreateUnorderedAccessView(tex.resource.Get(), nullptr, &view, tex.uav_handle.cpu);
    }
    return {};
}
} // namespace

namespace nori::graphics::resource
{
texture::texture(descriptor_allocator* descriptors) :
    output_handle{},
    srv_handle{},
    uav_handle{},
    format{},
    usage{},
    width{0},
    height{0},
    mip_levels{0},
    sample_count{0},
    descriptors_{descriptors}
{
}

texture::~texture()
{
    reset();
}

texture::texture(texture&& other) noexcept :
    resource{std::move(other.resource)},
    output_handle{std::exchange(other.output_handle, {})},
    srv_handle{std::exchange(other.srv_handle, {})},
    uav_handle{std::exchange(other.uav_handle, {})},
    mip_output_handles{std::move(other.mip_output_handles)},
    mip_srv_handles{std::move(other.mip_srv_handles)},
    format{other.format},
    usage{other.usage},
    states{std::move(other.states)},
    width{other.width},
    height{other.height},
    mip_levels{other.mip_levels},
    sample_count{other.sample_count},
    descriptors_{std::exchange(other.descriptors_, nullptr)}
{
}

texture& texture::operator=(texture&& other) noexcept
{
    if (this != &other)
    {
        reset();
        resource = std::move(other.resource);
        output_handle = std::exchange(other.output_handle, {});
        srv_handle = std::exchange(other.srv_handle, {});
        uav_handle = std::exchange(other.uav_handle, {});
        mip_output_handles = std::move(other.mip_output_handles);
        mip_srv_handles = std::move(other.mip_srv_handles);
        format = other.format;
        usage = other.usage;
        states = std::move(other.states);
        width = other.width;
        height = other.height;
        mip_levels = other.mip_levels;
        sample_count = other.sample_count;
        descriptors_ = std::exchange(other.descriptors_, nullptr);
    }
    return *this;
}

bool texture::contains(texture_region region) const
{
    if (region.mip_level >= mip_levels || region.width == 0 || region.height == 0)
    {
        return false;
    }
    const std::uint32_t mip_width{mip_extent(width, region.mip_level)};
    const std::uint32_t mip_height{mip_extent(height, region.mip_level)};
    return region.x < mip_width && region.y < mip_height && region.width <= mip_width - region.x && region.height <= mip_height - region.y;
}

bool texture::contains_copy_region(texture_region region) const
{
    if (!contains(region))
    {
        return false;
    }
    if (!is_block_compressed(format))
    {
        return true;
    }
    const std::uint32_t mip_width{mip_extent(width, region.mip_level)};
    const std::uint32_t mip_height{mip_extent(height, region.mip_level)};
    return region.x % 4 == 0 && region.y % 4 == 0 && (region.width % 4 == 0 || region.x + region.width == mip_width) && (region.height % 4 == 0 || region.y + region.height == mip_height);
}

void texture::reset()
{
    if (descriptors_)
    {
        descriptors_->free(output_handle);
        descriptors_->free(srv_handle);
        descriptors_->free(uav_handle);
        for (const auto& handle : mip_output_handles)
        {
            descriptors_->free(handle);
        }
        for (const auto& handle : mip_srv_handles)
        {
            descriptors_->free(handle);
        }
    }
    output_handle = {};
    srv_handle = {};
    uav_handle = {};
    mip_output_handles.clear();
    mip_srv_handles.clear();
    resource.Reset();
    descriptors_ = nullptr;
}

texture_manager::texture_manager(params args) :
    device_{args.device},
    descriptors_{args.descriptors},
    uploads_{args.uploads},
    queue_{args.queue}
{
}

texture_manager::~texture_manager() = default;

result<texture_handle> texture_manager::create(texture_desc desc)
{
    if ((desc.usage & texture_usage::unordered_access) != texture_usage::none)
    {
        if (const result<void> supported{validate_uav_support(device_, desc)}; !supported)
        {
            return std::unexpected{supported.error()};
        }
    }

    texture tex{descriptors_};
    tex.format = desc.format;
    tex.usage = desc.usage;
    const D3D12_RESOURCE_STATES initial_state{texture_idle_state(desc.usage)};
    const std::uint32_t plane_count{has_stencil(desc.format) ? 2u : 1u};
    tex.states = resource_states{initial_state, desc.mip_levels * plane_count};
    tex.width = desc.width;
    tex.height = desc.height;
    tex.mip_levels = desc.mip_levels;
    tex.sample_count = desc.sample_count;
    tex.resource = create_texture_resource(device_, desc, initial_state);
    if (!tex.resource)
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    if (const result<void> outputs{create_output_views(device_, descriptors_, tex)}; !outputs)
    {
        return std::unexpected{outputs.error()};
    }
    if (const result<void> views{create_shader_views(device_, descriptors_, tex)}; !views)
    {
        return std::unexpected{views.error()};
    }
    return textures_.emplace(std::move(tex));
}

result<texture_handle> texture_manager::create(nori::resource::image_view image)
{
    const std::optional<texture_format> format{to_texture_format(image.format)};
    if (!format)
    {
        return std::unexpected{error_code::unsupported};
    }
    if (image.width == 0 || image.height == 0 || image.width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION || image.height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION || image.mip_levels == 0 || image.mip_levels > static_cast<std::uint32_t>(std::bit_width(std::max(image.width, image.height))))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    std::size_t expected_size{};
    for (std::uint32_t mip{0}; mip < image.mip_levels; ++mip)
    {
        expected_size += compute_texture_layout(*format, mip_extent(image.width, mip), mip_extent(image.height, mip)).size;
    }
    if (image.data.size() != expected_size)
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const texture_desc desc{
        .format = *format,
        .width = image.width,
        .height = image.height,
        .mip_levels = static_cast<std::uint16_t>(image.mip_levels),
        .sample_count = 1,
        .usage = texture_usage::shader_resource | texture_usage::copy_destination
    };
    const result<texture_handle> handle{create(desc)};
    if (!handle)
    {
        return std::unexpected{handle.error()};
    }

    texture& tex{textures_.at(*handle)};
    std::size_t offset{};
    for (std::uint32_t mip{0}; mip < image.mip_levels; ++mip)
    {
        const std::uint32_t mip_width{mip_extent(image.width, mip)};
        const std::uint32_t mip_height{mip_extent(image.height, mip)};
        const texture_layout layout{compute_texture_layout(*format, mip_width, mip_height)};
        const std::span<const std::byte> mip_data{image.data.subspan(offset, layout.size)};
        if (!uploads_->upload_texture(
                tex.resource.Get(),
                tex.format,
                {0, 0, mip_width, mip_height, static_cast<std::uint16_t>(mip)},
                layout.row_size,
                layout.row_count,
                mip_data,
                layout.row_size,
                tex.states,
                D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE
            ))
        {
            destroy(*handle);
            return std::unexpected{error_code::command_failed};
        }
        offset += layout.size;
    }
    return *handle;
}

void texture_manager::destroy(texture_handle handle)
{
    queue_->release(std::move(textures_.at(handle)));
    textures_.erase(handle);
}

result<void> texture_manager::update(texture_handle handle, texture_region region, texture_data data)
{
    texture& tex{at(handle)};
    if (is_depth_format(tex.format) || tex.sample_count != 1)
    {
        return std::unexpected{error_code::unsupported};
    }
    if ((tex.usage & texture_usage::copy_destination) == texture_usage::none || !tex.contains_copy_region(region))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const texture_layout layout{compute_texture_layout(tex.format, region.width, region.height)};
    const std::uint64_t required_size{static_cast<std::uint64_t>(data.row_pitch) * (layout.row_count - 1) + layout.row_size};
    if (data.row_pitch < layout.row_size || data.data.size() < required_size)
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const D3D12_RESOURCE_STATES final_state{texture_idle_state(tex.usage)};
    if (!uploads_->upload_texture(tex.resource.Get(), tex.format, region, layout.row_size, layout.row_count, data.data, data.row_pitch, tex.states, final_state))
    {
        return std::unexpected{error_code::command_failed};
    }
    return {};
}

result<texture_handle> texture_manager::create_back_buffer(Microsoft::WRL::ComPtr<ID3D12Resource> back_buffer)
{
    const D3D12_RESOURCE_DESC desc{back_buffer->GetDesc()};

    texture tex{descriptors_};
    tex.resource = std::move(back_buffer);
    tex.format = texture_format::rgba8_unorm;
    tex.usage = texture_usage::render_target | texture_usage::copy_source | texture_usage::copy_destination;
    tex.states = resource_states{D3D12_RESOURCE_STATE_PRESENT, desc.MipLevels};
    tex.width = static_cast<std::uint32_t>(desc.Width);
    tex.height = desc.Height;
    tex.mip_levels = desc.MipLevels;
    tex.sample_count = desc.SampleDesc.Count;
    tex.output_handle = descriptors_->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    if (tex.output_handle.cpu.ptr == 0)
    {
        return std::unexpected{error_code::descriptor_allocation_failed};
    }
    device_->CreateRenderTargetView(tex.resource.Get(), nullptr, tex.output_handle.cpu);
    return textures_.emplace(std::move(tex));
}

texture texture_manager::release_back_buffer(texture_handle handle)
{
    texture tex{std::move(textures_.at(handle))};
    textures_.erase(handle);
    return tex;
}

texture& texture_manager::at(texture_handle handle)
{
    return textures_.at(handle);
}

D3D12_GPU_DESCRIPTOR_HANDLE texture_manager::srv(texture_handle handle) const
{
    const texture& tex{at(handle)};
    return tex.srv_handle.gpu;
}

D3D12_GPU_DESCRIPTOR_HANDLE texture_manager::srv(texture_handle handle, std::uint16_t mip_level) const
{
    const texture& tex{at(handle)};
    return tex.mip_srv_handles.empty() ? tex.srv_handle.gpu : tex.mip_srv_handles[mip_level].gpu;
}

D3D12_CPU_DESCRIPTOR_HANDLE texture_manager::rtv(texture_handle handle, std::uint16_t mip_level) const
{
    const texture& tex{at(handle)};

    return mip_level == 0 ? tex.output_handle.cpu : tex.mip_output_handles[mip_level - 1].cpu;
}

const texture& texture_manager::at(texture_handle handle) const
{
    return textures_.at(handle);
}
} // namespace nori::graphics::resource
