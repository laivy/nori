#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "system_scheduler.hpp"

namespace nori::ecs
{
world::system_scheduler::system_scheduler() :
    fixed_update_accumulator_seconds_{0.0}
{
}

void world::system_scheduler::update(const system_update_config& config, world& target, float unscaled_delta_seconds, float time_scale)
{
    if (!std::isfinite(unscaled_delta_seconds) || unscaled_delta_seconds < 0.0f)
    {
        return;
    }

    const double scaled_delta_seconds{static_cast<double>(unscaled_delta_seconds) * time_scale};
    if (scaled_delta_seconds > std::numeric_limits<float>::max())
    {
        return;
    }

    const float frame_delta_seconds{static_cast<float>(scaled_delta_seconds)};
    const system_update_context pre_context{target, commands_, frame_delta_seconds, unscaled_delta_seconds, 0.0f};
    if (config.fixed_update_hz > 0)
    {
        fixed_update_accumulator_seconds_ += frame_delta_seconds;
    }
    update_group(system_update_group::pre_update, pre_context);

    float fixed_alpha{0.0f};
    if (config.fixed_update_hz > 0)
    {
        const float fixed_delta_seconds{1.0f / config.fixed_update_hz};
        if (time_scale > 0.0f)
        {
            const system_update_context fixed_context{target, commands_, fixed_delta_seconds, fixed_delta_seconds / time_scale, 0.0f};
            for (std::int64_t ticks{0}; ticks < config.max_fixed_updates && fixed_update_accumulator_seconds_ >= fixed_delta_seconds; ++ticks)
            {
                update_group(system_update_group::fixed_update, fixed_context);
                fixed_update_accumulator_seconds_ -= fixed_delta_seconds;
            }
            if (config.fixed_update_backlog == fixed_update_backlog_policy::discard && fixed_update_accumulator_seconds_ >= fixed_delta_seconds)
            {
                fixed_update_accumulator_seconds_ = std::fmod(fixed_update_accumulator_seconds_, static_cast<double>(fixed_delta_seconds));
            }
        }
        fixed_alpha = std::clamp(
            static_cast<float>(fixed_update_accumulator_seconds_ / static_cast<double>(fixed_delta_seconds)),
            0.0f,
            1.0f
        );
    }

    const system_update_context frame_context{target, commands_, frame_delta_seconds, unscaled_delta_seconds, fixed_alpha};
    update_group(system_update_group::update, frame_context);
    update_group(system_update_group::post_update, frame_context);
}

bool world::system_scheduler::has_system(std::size_t type_id) const
{
    return find_system(type_id) != nullptr;
}

bool world::system_scheduler::add_system(std::size_t type_id, system_update_group group, std::unique_ptr<system> instance)
{
    if (has_system(type_id))
    {
        return false;
    }

    if (type_id >= locations_.size())
    {
        locations_.resize(type_id + 1);
    }

    std::vector<schedule_entry>& entries{schedule_[std::to_underlying(group)]};
    entries.push_back({.instance = std::move(instance), .enabled = true});
    locations_[type_id] = system_location{.group = group, .index = entries.size() - 1};
    return true;
}

bool world::system_scheduler::set_enabled(std::size_t type_id, bool enabled)
{
    schedule_entry* const entry{find_system(type_id)};
    if (entry == nullptr)
    {
        return false;
    }
    entry->enabled = enabled;
    return true;
}

world::system_scheduler::schedule_entry* world::system_scheduler::find_system(std::size_t type_id)
{
    if (type_id >= locations_.size() || !locations_[type_id])
    {
        return nullptr;
    }

    const system_location location{*locations_[type_id]};
    return &schedule_[std::to_underlying(location.group)][location.index];
}

const world::system_scheduler::schedule_entry* world::system_scheduler::find_system(std::size_t type_id) const
{
    if (type_id >= locations_.size() || !locations_[type_id])
    {
        return nullptr;
    }

    const system_location location{*locations_[type_id]};
    return &schedule_[std::to_underlying(location.group)][location.index];
}

void world::system_scheduler::update_group(system_update_group group, const system_update_context& context)
{
    std::vector<schedule_entry>& entries{schedule_[std::to_underlying(group)]};
    const std::size_t count{entries.size()};
    for (std::size_t i{0}; i < count; ++i)
    {
        if (entries[i].enabled)
        {
            entries[i].instance->update(context);
        }
    }
    commands_.flush(context.world);
}
} // namespace nori::ecs
