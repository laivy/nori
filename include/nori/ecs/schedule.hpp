#pragma once
#include <concepts>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <nori/ecs/command_buffer.hpp>
#include <nori/ecs/detail/type_id.hpp>
#include <nori/ecs/system.hpp>

namespace nori::ecs
{
class schedule
{
public:
    schedule();
    ~schedule();

    schedule(const schedule&) = delete;
    schedule(schedule&& other) noexcept;
    schedule& operator=(const schedule&) = delete;
    schedule& operator=(schedule&& other) noexcept;

    template <system_type System, typename... Args>
    requires std::constructible_from<System, Args...>
    bool add_system(Args&&... args)
    {
        const std::size_t id{detail::type_id<detail::type_domain::system, System>()};
        if (has_system(id))
        {
            return false;
        }
        add_system(id, std::make_unique<System>(std::forward<Args>(args)...));
        return true;
    }

    template <system_type System>
    bool has_system() const
    {
        return has_system(detail::type_id<detail::type_domain::system, System>());
    }

    template <system_type System>
    bool set_enabled(bool enabled)
    {
        return set_enabled(detail::type_id<detail::type_domain::system, System>(), enabled);
    }

    void run(world& target);

private:
    struct entry
    {
        std::unique_ptr<system> instance;
        bool enabled;
    };

    bool has_system(std::size_t type_id) const;
    void add_system(std::size_t type_id, std::unique_ptr<system> instance);
    bool set_enabled(std::size_t type_id, bool enabled);

    std::vector<entry> entries_;
    std::vector<std::optional<std::size_t>> indices_;
    command_buffer commands_;
};
} // namespace nori::ecs
