#include <cassert>
#include <utility>

#include "command_queue.hpp"
#include "compare_op.hpp"
#include "resource/sampler_manager.hpp"

namespace
{
constexpr D3D12_TEXTURE_ADDRESS_MODE to_address_mode(nori::graphics::sampler_address_mode value)
{
    switch (value)
    {
    case nori::graphics::sampler_address_mode::wrap:
    {
        return D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    }
    case nori::graphics::sampler_address_mode::mirror:
    {
        return D3D12_TEXTURE_ADDRESS_MODE_MIRROR;
    }
    case nori::graphics::sampler_address_mode::clamp:
    {
        return D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    }
    case nori::graphics::sampler_address_mode::border:
    {
        return D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    }
    default:
        std::unreachable();
    }
}

constexpr D3D12_FILTER_TYPE to_filter_type(nori::graphics::sampler_filter value)
{
    assert(value != nori::graphics::sampler_filter::anisotropic);
    return value == nori::graphics::sampler_filter::point ? D3D12_FILTER_TYPE_POINT : D3D12_FILTER_TYPE_LINEAR;
}
} // namespace

namespace nori::graphics::resource
{
sampler_manager::sampler_manager(params args) :
    device_{args.device},
    descriptors_{args.descriptors},
    queue_{args.queue}
{
}

unique_sampler_handle sampler_manager::create(sampler_desc desc)
{
    unique_descriptor_handle handle{descriptors_->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)};
    if (!handle)
    {
        return {};
    }

    const bool anisotropic{desc.min_filter == sampler_filter::anisotropic || desc.mag_filter == sampler_filter::anisotropic || desc.mip_filter == sampler_filter::anisotropic};
    const D3D12_FILTER_REDUCTION_TYPE reduction{desc.comparison ? D3D12_FILTER_REDUCTION_TYPE_COMPARISON : D3D12_FILTER_REDUCTION_TYPE_STANDARD};
    const D3D12_SAMPLER_DESC d3d12_desc{
        .Filter = anisotropic ? D3D12_ENCODE_ANISOTROPIC_FILTER(reduction) : D3D12_ENCODE_BASIC_FILTER(to_filter_type(desc.min_filter), to_filter_type(desc.mag_filter), to_filter_type(desc.mip_filter), reduction),
        .AddressU = to_address_mode(desc.address_u),
        .AddressV = to_address_mode(desc.address_v),
        .AddressW = to_address_mode(desc.address_w),
        .MaxAnisotropy = anisotropic ? desc.maximum_anisotropy : 1,
        .ComparisonFunc = to_compare_op(desc.comparison.value_or(compare_op::never)),
        .MinLOD = desc.minimum_lod,
        .MaxLOD = desc.maximum_lod,
    };
    device_->CreateSampler(&d3d12_desc, handle.get().cpu);
    return unique_sampler_handle{samplers_.emplace(std::move(handle)), {this}};
}

void sampler_manager::destroy(sampler_handle handle)
{
    queue_->release(std::move(samplers_.at(handle)));
    samplers_.erase(handle);
}

D3D12_GPU_DESCRIPTOR_HANDLE sampler_manager::descriptor(sampler_handle handle) const
{
    return samplers_.at(handle).get().gpu;
}
} // namespace nori::graphics::resource
