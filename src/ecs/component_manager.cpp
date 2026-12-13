#include <nori/ecs/detail/component_manager.hpp>

namespace nori::ecs::detail
{
void component_manager::remove_all(world& owner, const entity_manager& entities, entity handle)
{
    for (std::size_t i{0}; i < active_pools_.size(); ++i)
    {
        if (!entities.is_valid(handle))
        {
            break;
        }
        active_pools_[i]->remove(owner, handle);
    }
}

void component_manager::clear(world& owner, const entity_manager& entities)
{
    for (std::size_t i{0}; i < active_pools_.size(); ++i)
    {
        active_pools_[i]->clear(owner, entities);
    }
}
} // namespace nori::ecs::detail
