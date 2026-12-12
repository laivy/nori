#pragma once
#include <concepts>
#include <cstdint>
#include <type_traits>

namespace nori::ecs
{
class command_buffer;
class world;

enum class system_update_group
{
    pre_update,
    fixed_update,
    update,
    post_update
};

enum class fixed_update_backlog_policy
{
    preserve,
    discard
};

struct system_update_config
{
    std::uint16_t fixed_update_hz;
    std::int64_t max_fixed_updates;
    fixed_update_backlog_policy fixed_update_backlog;
};

struct system_update_context
{
    nori::ecs::world& world;
    nori::ecs::command_buffer& commands;
    float delta_seconds;
    float unscaled_delta_seconds;
    float fixed_alpha;
};

class system
{
public:
    virtual ~system() = default;

    virtual void update(const system_update_context& context) = 0;
};

template <typename T>
concept system_type =
    std::same_as<T, std::remove_cvref_t<T>> &&
    std::derived_from<T, system>;
} // namespace nori::ecs
