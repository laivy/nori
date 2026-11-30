#pragma once
#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace nori::resource
{
struct binary_view;

struct binary
{
    constexpr bool operator==(const binary&) const = default;

    constexpr operator binary_view() const& noexcept;
    constexpr operator binary_view() const&& = delete;

    std::vector<std::byte> data;
};

struct binary_view
{
    constexpr bool operator==(const binary_view& rhs) const noexcept
    {
        return std::ranges::equal(data, rhs.data);
    }

    std::span<const std::byte> data;
};

constexpr binary::operator binary_view() const& noexcept
{
    return binary_view{data};
}
} // namespace nori::resource
