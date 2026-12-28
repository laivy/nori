#include <algorithm>

#include <directx/d3dx12.h>

#include "resource_states.hpp"

namespace
{
constexpr bool is_read_only(D3D12_RESOURCE_STATES state)
{
    constexpr D3D12_RESOURCE_STATES read_states{static_cast<D3D12_RESOURCE_STATES>(D3D12_RESOURCE_STATE_GENERIC_READ | D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_RESOLVE_SOURCE)};
    return state != D3D12_RESOURCE_STATE_COMMON && (state & ~read_states) == 0;
}
} // namespace

namespace nori::graphics
{
resource_states::resource_states() :
    states_{D3D12_RESOURCE_STATE_COMMON}
{
}

resource_states::resource_states(D3D12_RESOURCE_STATES initial_state, std::uint32_t subresource_count) :
    states_(subresource_count, initial_state)
{
}

void resource_states::transition(ID3D12GraphicsCommandList* command_list, ID3D12Resource* resource, D3D12_RESOURCE_STATES target, std::uint32_t subresource)
{
    const auto emit = [&](D3D12_RESOURCE_STATES& state, std::uint32_t index)
    {
        D3D12_RESOURCE_STATES next{target};
        if (is_read_only(state) && is_read_only(target))
        {
            // 연속 읽기 상태를 보존하여 다음 쓰기 전이에서 모든 읽기 접근 동기화
            next = static_cast<D3D12_RESOURCE_STATES>(state | target);
        }
        if (state != next)
        {
            const CD3DX12_RESOURCE_BARRIER barrier{CD3DX12_RESOURCE_BARRIER::Transition(resource, state, next, index)};
            command_list->ResourceBarrier(1, &barrier);
            state = next;
        }
        else if (state == D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
        {
            const CD3DX12_RESOURCE_BARRIER barrier{CD3DX12_RESOURCE_BARRIER::UAV(resource)};
            command_list->ResourceBarrier(1, &barrier);
        }
        return state;
    };
    if (subresource != D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES)
    {
        emit(states_[subresource], subresource);
        return;
    }
    if (std::ranges::all_of(states_, [&](D3D12_RESOURCE_STATES state)
    {
        return state == states_.front();
    }))
    {
        const D3D12_RESOURCE_STATES next{emit(states_.front(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES)};
        std::ranges::fill(states_, next);
        return;
    }
    for (std::uint32_t index{0}; index < states_.size(); ++index)
    {
        emit(states_[index], index);
    }
}
} // namespace nori::graphics
