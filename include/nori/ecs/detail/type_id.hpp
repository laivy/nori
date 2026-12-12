#pragma once
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <string_view>

namespace nori::ecs::detail
{
enum class type_domain : std::uint8_t
{
    singleton,
    component,
    system
};

template <typename T>
consteval std::string_view type_name() noexcept
{
    return std::source_location::current().function_name();
}

consteval std::uint64_t hash_type_name(std::string_view name) noexcept
{
    std::uint64_t hash{14695981039346656037ull};
    for (const char ch : name)
    {
        hash ^= static_cast<unsigned char>(ch);
        hash *= 1099511628211ull;
    }
    return hash;
}

template <typename T>
consteval std::uint64_t type_hash() noexcept
{
    return hash_type_name(type_name<T>());
}

std::size_t resolve_type_id(type_domain domain, std::uint64_t hash, std::string_view name, std::size_t size, std::size_t alignment);

template <type_domain Domain, typename T>
inline std::size_t type_id()
{
    static const std::size_t value{resolve_type_id(Domain, type_hash<T>(), type_name<T>(), sizeof(T), alignof(T))};
    return value;
}
} // namespace nori::ecs::detail
