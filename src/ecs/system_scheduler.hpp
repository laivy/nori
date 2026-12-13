#pragma once
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <nori/ecs/command_buffer.hpp>
#include <nori/ecs/world.hpp>

namespace nori::ecs
{
class world::system_scheduler
{
public:
    system_scheduler();

    void update(const system_update_config& config, world& target, float unscaled_delta_seconds, float time_scale);

    bool has_system(std::size_t type_id) const;
    bool add_system(std::size_t type_id, system_update_group group, std::unique_ptr<system> instance);

    bool set_enabled(std::size_t type_id, bool enabled);

private:
    struct schedule_entry
    {
        std::unique_ptr<system> instance;
        bool enabled;
    };

    struct system_location
    {
        system_update_group group;
        std::size_t index;
    };

    schedule_entry* find_system(std::size_t type_id);
    const schedule_entry* find_system(std::size_t type_id) const;

    void update_group(system_update_group group, const system_update_context& context);

    std::array<std::vector<schedule_entry>, std::to_underlying(system_update_group::post_update) + 1> schedule_;
    std::vector<std::optional<system_location>> locations_;
    command_buffer commands_;
    double fixed_update_accumulator_seconds_;
};
} // namespace nori::ecs
