#include <cmath>

#include <nori/ecs/world.hpp>

#include "system_scheduler.hpp"

namespace nori::ecs
{
world::world() :
    world{{60, 4, fixed_update_backlog_policy::preserve}}
{
}

world::world(system_update_config config) :
    system_config_{config},
    time_scale_{1.0f}
{
}

world::~world() = default;

void world::set_time_scale(float scale)
{
    if (!std::isfinite(scale) || scale < 0.0f)
    {
        return;
    }
    time_scale_ = scale;
}

float world::time_scale() const
{
    return time_scale_;
}

void world::update(float delta_seconds)
{
    if (scheduler_)
    {
        scheduler_->update(system_config_, *this, delta_seconds, time_scale_);
    }
}

entity world::create()
{
    return entities_.allocate();
}

bool world::destroy(entity handle)
{
    if (!is_valid(handle))
    {
        return false;
    }

    components_.remove_all(*this, entities_, handle);
    if (is_valid(handle))
    {
        entities_.deallocate(handle.index);
    }
    return true;
}

void world::clear()
{
    components_.clear(*this, entities_);
    entities_.clear();
}

bool world::is_valid(entity handle) const
{
    return entities_.is_valid(handle);
}

std::size_t world::entity_count() const
{
    return entities_.alive_count();
}

bool world::has_system(std::size_t type_id) const
{
    return scheduler_ && scheduler_->has_system(type_id);
}

bool world::add_system(std::size_t type_id, system_update_group group, std::unique_ptr<system> instance)
{
    if (!scheduler_)
    {
        scheduler_ = std::make_unique<system_scheduler>();
    }
    return scheduler_->add_system(type_id, group, std::move(instance));
}

bool world::set_system_enabled(std::size_t type_id, bool enabled)
{
    return scheduler_ && scheduler_->set_enabled(type_id, enabled);
}
} // namespace nori::ecs
