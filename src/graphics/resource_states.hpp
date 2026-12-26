#pragma once
#include <cstdint>
#include <vector>

#include <directx/d3d12.h>

#include <nori/graphics/texture.hpp>

namespace nori::graphics
{
class resource_states
{
public:
    resource_states();
    explicit resource_states(D3D12_RESOURCE_STATES initial_state, std::uint32_t subresource_count = 1);

    void transition(ID3D12GraphicsCommandList* command_list, ID3D12Resource* resource, D3D12_RESOURCE_STATES target, std::uint32_t subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES);

private:
    std::vector<D3D12_RESOURCE_STATES> states_;
};

constexpr D3D12_RESOURCE_STATES texture_idle_state(texture_usage usage)
{
    return (usage & texture_usage::shader_resource) != texture_usage::none ? D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE : D3D12_RESOURCE_STATE_COMMON;
}
} // namespace nori::graphics
