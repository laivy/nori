#include <nori/ecs/detail/component_manager.hpp>

namespace nori::ecs::detail
{
component_manager::hook_set* component_manager::component_pool_base::find_hooks()
{
    return hooks_.get();
}

component_manager::hook_set& component_manager::component_pool_base::get_or_create_hooks()
{
    if (!hooks_)
    {
        hooks_ = std::make_unique<hook_set>();
    }
    return *hooks_;
}

bool component_manager::component_pool_base::remove(world& owner, entity handle)
{
    const std::uint32_t position{index_of(handle.index)};
    if (position == invalid_dense_index)
    {
        return false;
    }

    if (hooks_ && hooks_->on_remove.is_bound())
    {
        hooks_->on_remove.broadcast(owner, handle, position);
    }

    erase_at(position);
    return true;
}

void component_manager::component_pool_base::clear(world& owner, const entity_manager& entities)
{
    if (hooks_ && hooks_->on_remove.is_bound())
    {
        while (!packed_.empty())
        {
            remove(owner, entities.make_handle(packed_.back()));
        }
        sparse_pages_.clear();
        return;
    }

    packed_.clear();
    sparse_pages_.clear();
    clear_storage();
}

void component_manager::component_pool_base::erase_at(std::uint32_t position)
{
    const std::uint32_t entity_index{packed_[position]};
    erase_value(position);
    if (position != packed_.size() - 1)
    {
        packed_[position] = packed_.back();
        set_sparse_slot(packed_[position], position);
    }
    packed_.pop_back();
    set_sparse_slot(entity_index, invalid_dense_index);
}

void component_manager::component_pool_base::set_sparse_slot(std::uint32_t entity_index, std::uint32_t dense_index)
{
    (*sparse_pages_[entity_index / sparse_page_size])[entity_index % sparse_page_size] = dense_index;
}

void component_manager::remove_all(world& owner, entity handle)
{
    for (std::size_t i{0}; i < active_pools_.size(); ++i)
    {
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
