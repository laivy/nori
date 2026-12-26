#include <nori/ecs/schedule.hpp>

namespace nori::ecs
{
schedule::schedule() = default;
schedule::~schedule() = default;

schedule::schedule(schedule&& other) noexcept = default;
schedule& schedule::operator=(schedule&& other) noexcept = default;

void schedule::run(world& target)
{
    const system_context context{target, commands_};
    // Capture count so systems added during run are deferred to the next run
    const std::size_t count{entries_.size()};
    for (std::size_t i{0}; i < count; ++i)
    {
        if (entries_[i].enabled)
        {
            entries_[i].instance->run(context);
        }
    }
    commands_.flush(target);
}

bool schedule::has_system(std::size_t type_id) const
{
    return type_id < indices_.size() && indices_[type_id].has_value();
}

void schedule::add_system(std::size_t type_id, std::unique_ptr<system> instance)
{
    if (type_id >= indices_.size())
    {
        indices_.resize(type_id + 1);
    }

    entries_.push_back(entry{.instance = std::move(instance), .enabled = true});
    indices_[type_id] = entries_.size() - 1;
}

bool schedule::set_enabled(std::size_t type_id, bool enabled)
{
    if (!has_system(type_id))
    {
        return false;
    }

    entries_[*indices_[type_id]].enabled = enabled;
    return true;
}
} // namespace nori::ecs
