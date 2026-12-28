#pragma once
#include <concepts>
#include <type_traits>

namespace nori::ecs
{
class command_buffer;
class world;

struct system_context
{
    world& owner;
    command_buffer& commands;
};

class system
{
public:
    virtual ~system() = default;

    virtual void run(const system_context& context) = 0;
};

template <typename T>
concept system_type =
    std::same_as<T, std::remove_cvref_t<T>> &&
    std::derived_from<T, system>;
} // namespace nori::ecs
