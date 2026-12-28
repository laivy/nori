#include <cstdint>
#include <cstring>

#include <directx/d3dx12.h>

#include "command_queue.hpp"
#include "format.hpp"
#include "resource/texture_manager.hpp"
#include "resource_states.hpp"
#include "upload_manager.hpp"

namespace nori::graphics
{
upload_manager::upload_manager(params args) :
    device_{args.device},
    queue_{args.queue}
{
}

bool upload_manager::upload_buffer(ID3D12Resource* destination, std::uint64_t destination_offset, std::span<const std::byte> data, resource_states& states, D3D12_RESOURCE_STATES after_state)
{
    const CD3DX12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_UPLOAD};
    const CD3DX12_RESOURCE_DESC desc{CD3DX12_RESOURCE_DESC::Buffer(data.size())};
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    if (FAILED(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer))))
    {
        return false;
    }
    void* mapped{};
    if (FAILED(buffer->Map(0, nullptr, &mapped)))
    {
        return false;
    }
    std::memcpy(mapped, data.data(), data.size());
    buffer->Unmap(0, nullptr);
    ID3D12GraphicsCommandList* const list{queue_->record()};
    if (!list)
    {
        return false;
    }
    queue_->retain(buffer.Get());
    queue_->retain(destination);
    states.transition(list, destination, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(destination, destination_offset, buffer.Get(), 0, data.size());
    states.transition(list, destination, after_state);
    return true;
}

bool upload_manager::upload_texture(resource::texture& destination, texture_region region, texture_layout layout, texture_data source)
{
    const texture_copy_footprint copy{compute_copy_footprint(device_, destination.format, region.width, region.height)};
    const CD3DX12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_UPLOAD};
    const CD3DX12_RESOURCE_DESC desc{CD3DX12_RESOURCE_DESC::Buffer(copy.size)};
    Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
    if (FAILED(device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer))))
    {
        return false;
    }

    std::byte* mapped{};
    if (FAILED(buffer->Map(0, nullptr, reinterpret_cast<void**>(&mapped))))
    {
        return false;
    }
    const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& footprint{copy.placement};
    for (std::uint32_t row{0}; row < layout.row_count; ++row)
    {
        std::memcpy(
            mapped + footprint.Offset + static_cast<std::size_t>(row) * footprint.Footprint.RowPitch,
            source.data.data() + static_cast<std::size_t>(row) * source.row_pitch,
            layout.row_size
        );
    }
    buffer->Unmap(0, nullptr);

    ID3D12GraphicsCommandList* const list{queue_->record()};
    if (!list)
    {
        return false;
    }
    queue_->retain(buffer.Get());
    ID3D12Resource* const resource{destination.resource.Get()};
    queue_->retain(resource);

    const std::uint32_t subresource{region.mip_level};
    destination.states.transition(list, resource, D3D12_RESOURCE_STATE_COPY_DEST, subresource);
    const CD3DX12_TEXTURE_COPY_LOCATION destination_location{resource, subresource};
    const CD3DX12_TEXTURE_COPY_LOCATION source_location{buffer.Get(), footprint};
    list->CopyTextureRegion(&destination_location, region.x, region.y, 0, &source_location, nullptr);
    destination.states.transition(list, resource, texture_idle_state(destination.usage), subresource);
    return true;
}
} // namespace nori::graphics
