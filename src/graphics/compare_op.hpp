#pragma once
#include <utility>

#include <directx/d3d12.h>

#include <nori/graphics/compare_op.hpp>

namespace nori::graphics
{
constexpr D3D12_COMPARISON_FUNC to_compare_op(compare_op value)
{
    switch (value)
    {
    case compare_op::never:
    {
        return D3D12_COMPARISON_FUNC_NEVER;
    }
    case compare_op::less:
    {
        return D3D12_COMPARISON_FUNC_LESS;
    }
    case compare_op::equal:
    {
        return D3D12_COMPARISON_FUNC_EQUAL;
    }
    case compare_op::less_equal:
    {
        return D3D12_COMPARISON_FUNC_LESS_EQUAL;
    }
    case compare_op::greater:
    {
        return D3D12_COMPARISON_FUNC_GREATER;
    }
    case compare_op::not_equal:
    {
        return D3D12_COMPARISON_FUNC_NOT_EQUAL;
    }
    case compare_op::greater_equal:
    {
        return D3D12_COMPARISON_FUNC_GREATER_EQUAL;
    }
    case compare_op::always:
    {
        return D3D12_COMPARISON_FUNC_ALWAYS;
    }
    default:
        std::unreachable();
    }
}
} // namespace nori::graphics
