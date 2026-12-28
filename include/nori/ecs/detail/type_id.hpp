#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace nori::ecs::detail
{
enum class type_domain : std::uint8_t
{
    singleton,
    component,
    system
};

template <type_domain Domain>
std::size_t next_type_id()
{
    static std::atomic<std::size_t> next{0};
    return next.fetch_add(1, std::memory_order_relaxed);
}

template <type_domain Domain, typename T>
std::size_t type_id()
{
    static const std::size_t value{next_type_id<Domain>()};
    return value;
}
} // namespace nori::ecs::detail
