#include <array>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

#include <nori/core/abort.hpp>
#include <nori/ecs/detail/type_id.hpp>

namespace
{
struct type_record
{
    std::string name;
    std::size_t size;
    std::size_t alignment;
};

struct domain_registry
{
    std::mutex mutex;
    std::unordered_map<std::uint64_t, std::size_t> ids;
    std::deque<type_record> records;
};

domain_registry& registry_for(nori::ecs::detail::type_domain domain)
{
    static std::array<domain_registry, std::to_underlying(nori::ecs::detail::type_domain::system) + 1> registries;
    return registries[std::to_underlying(domain)];
}
} // namespace

namespace nori::ecs::detail
{
std::size_t resolve_type_id(type_domain domain, std::uint64_t hash, std::string_view name, std::size_t size, std::size_t alignment)
{
    domain_registry& registry{registry_for(domain)};
    std::scoped_lock lock{registry.mutex};

    if (const auto it{registry.ids.find(hash)}; it != registry.ids.end())
    {
        const type_record& existing{registry.records[it->second]};
        if (existing.name != name || existing.size != size || existing.alignment != alignment)
        {
            core::abort("ECS type_id hash collision or mismatched type layout");
        }
        return it->second;
    }

    const std::size_t id{registry.records.size()};
    registry.ids.reserve(id + 1);
    registry.records.push_back(type_record{
        .name = std::string{name},
        .size = size,
        .alignment = alignment
    });
    registry.ids.emplace(hash, id);
    return id;
}
} // namespace nori::ecs::detail
