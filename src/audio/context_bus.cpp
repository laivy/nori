#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "context.hpp"

namespace nori::audio
{
result<bus_handle> context::create_bus(bus_desc desc)
{
    if (desc.parent && !buses_.contains(desc.parent))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const float initial_volume{desc.volume.value_or(1.0f)};
    if (!is_valid_volume(initial_volume))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const std::uint32_t depth{bus_depth(desc.parent) + 1};
    if (depth > max_bus_depth)
    {
        return std::unexpected{error_code::bus_depth_exceeded};
    }

    std::unique_ptr<ma_sound_group> group{std::make_unique<ma_sound_group>()};
    ma_sound_group* const parent_group{desc.parent ? buses_[desc.parent].group.get() : nullptr};
    constexpr ma_uint32 flags{MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION};
    if (ma_sound_group_init(engine_.get(), flags, parent_group, group.get()) != MA_SUCCESS)
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    ma_sound_group_set_volume(group.get(), desc.muted ? 0.0f : initial_volume);

    bus_entry entry{
        .group = std::move(group),
        .parent = desc.parent,
        .volume = initial_volume,
        .muted = desc.muted,
        .paused = false
    };
    return buses_.emplace(std::move(entry));
}

void context::destroy(bus_handle handle)
{
    if (!buses_.contains(handle))
    {
        return;
    }

    const bus_handle replacement_parent{buses_[handle].parent};
    ma_node* const replacement_node{destination_node(replacement_parent)};

    erase_one_shots([handle](const one_shot_entry& entry)
    {
        return entry.bus == handle;
    });

    for (auto& [_, entry] : voices_)
    {
        if (entry.bus == handle)
        {
            reset_voice_entry(entry);
        }
    }

    for (auto& [_, child] : buses_)
    {
        if (child.parent == handle)
        {
            child.parent = replacement_parent;
            [[maybe_unused]] const ma_result res{ma_node_attach_output_bus(child.group.get(), 0, replacement_node, 0)};
            assert(res == MA_SUCCESS);
        }
    }

    ma_sound_group_uninit(buses_[handle].group.get());
    buses_.erase(handle);

    sync_pause_states();
}

float context::volume(bus_handle handle) const
{
    assert(buses_.contains(handle));
    return buses_[handle].volume;
}

void context::set_volume(bus_handle handle, float volume)
{
    assert(buses_.contains(handle));
    assert(is_valid_volume(volume));
    bus_entry& entry{buses_[handle]};
    entry.volume = volume;
    if (!entry.muted)
    {
        ma_sound_group_set_volume(entry.group.get(), entry.volume);
    }
}

bool context::is_muted(bus_handle handle) const
{
    assert(buses_.contains(handle));
    return buses_[handle].muted;
}

void context::set_muted(bus_handle handle, bool muted)
{
    assert(buses_.contains(handle));
    bus_entry& entry{buses_[handle]};
    entry.muted = muted;
    ma_sound_group_set_volume(entry.group.get(), entry.muted ? 0.0f : entry.volume);
}

void context::pause(bus_handle handle)
{
    assert(buses_.contains(handle));
    buses_[handle].paused = true;
    sync_pause_states();
}

void context::resume(bus_handle handle)
{
    assert(buses_.contains(handle));
    buses_[handle].paused = false;
    sync_pause_states();
}

bool context::is_paused(bus_handle handle) const
{
    assert(buses_.contains(handle));
    return buses_[handle].paused;
}

ma_node* context::destination_node(bus_handle bus) const
{
    if (bus)
    {
        return static_cast<ma_node*>(buses_[bus].group.get());
    }
    return ma_engine_get_endpoint(engine_.get());
}

std::uint32_t context::bus_depth(bus_handle bus) const
{
    std::uint32_t depth{0};
    bus_handle current{bus};
    while (current)
    {
        ++depth;
        current = buses_[current].parent;
    }
    return depth;
}

bool context::is_bus_hierarchy_paused(bus_handle bus) const
{
    bus_handle current{bus};
    while (current)
    {
        const bus_entry& entry{buses_[current]};
        if (entry.paused)
        {
            return true;
        }
        current = entry.parent;
    }
    return false;
}
} // namespace nori::audio
