#include <nori/ecs/world.hpp>

namespace nori::ecs
{
world::world() = default;
world::~world() = default;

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

    components_.remove_all(*this, handle);
    entities_.deallocate(handle.index);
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
} // namespace nori::ecs
