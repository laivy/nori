#pragma once
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#include <nori/ecs/detail/component_type.hpp>
#include <nori/ecs/entity.hpp>
#include <nori/ecs/world.hpp>

namespace nori::ecs
{
class command_buffer
{
public:
    class entity_builder
    {
    public:
        explicit entity_builder(command_buffer* buffer, std::size_t slot) noexcept :
            buffer_{buffer},
            slot_{slot}
        {
        }

        template <detail::component_type Component, typename... Args>
        requires std::constructible_from<Component, Args...>
        entity_builder& add(Args&&... args)
        {
            buffer_->push_command<Component>(&command_buffer::execute_add_pending<Component>, {.slot = slot_}, std::forward<Args>(args)...);
            return *this;
        }

        template <detail::component_type Component, typename... Args>
        requires std::constructible_from<Component, Args...>
        entity_builder& set(Args&&... args)
        {
            buffer_->push_command<Component>(&command_buffer::execute_set_pending<Component>, {.slot = slot_}, std::forward<Args>(args)...);
            return *this;
        }

    private:
        command_buffer* buffer_;
        std::size_t slot_;
    };

    command_buffer();
    ~command_buffer();

    command_buffer(const command_buffer&) = delete;
    command_buffer(command_buffer&& other) noexcept;
    command_buffer& operator=(const command_buffer&) = delete;
    command_buffer& operator=(command_buffer&& other) noexcept;

    entity_builder create();
    void destroy(entity handle);

    template <detail::component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    void add(entity handle, Args&&... args)
    {
        push_command<Component>(&execute_add<Component>, {.handle = handle}, std::forward<Args>(args)...);
    }

    template <detail::component_type Component, typename... Args>
    requires std::constructible_from<Component, Args...>
    void set(entity handle, Args&&... args)
    {
        push_command<Component>(&execute_set<Component>, {.handle = handle}, std::forward<Args>(args)...);
    }

    template <detail::component_type Component>
    void remove(entity handle)
    {
        entries_.push_back(command_entry{
            .payload = nullptr,
            .execute = &execute_remove<Component>,
            .destroy = nullptr,
            .target = {.handle = handle}
        });
    }

    template <typename Function>
    requires std::invocable<std::decay_t<Function>&, world&> && std::constructible_from<std::decay_t<Function>, Function&&> && std::is_nothrow_destructible_v<std::decay_t<Function>>
    void defer(Function&& callback)
    {
        using stored_type = std::decay_t<Function>;
        push_command<stored_type>(&execute_defer<stored_type>, {}, std::forward<Function>(callback));
    }

    void flush(world& target);
    void clear() noexcept;
    bool empty() const noexcept;

private:
    struct chunk
    {
        std::unique_ptr<std::byte[]> data;
        std::size_t capacity;
        std::size_t used;
    };

    struct execution_context
    {
        world& target;
        std::vector<entity> created_entities;
    };

    union target_ref
    {
        entity handle;
        std::size_t slot;
    };

    using execute_fn = void (*)(void*, target_ref, execution_context&);
    using destroy_fn = void (*)(void*) noexcept;

    struct command_entry
    {
        void* payload;
        execute_fn execute;
        destroy_fn destroy;
        target_ref target;
    };

    void* allocate(std::size_t size, std::size_t alignment);

    template <typename Payload>
    static void destroy_payload(void* raw) noexcept
    {
        std::destroy_at(std::launder(static_cast<Payload*>(raw)));
    }

    template <typename Payload, typename... Args>
    void push_command(execute_fn execute, target_ref target, Args&&... args)
    {
        void* const raw{allocate(sizeof(Payload), alignof(Payload))};
        Payload* const payload{std::construct_at(static_cast<Payload*>(raw), std::forward<Args>(args)...)};
        entries_.push_back(command_entry{
            .payload = payload,
            .execute = execute,
            .destroy = std::is_trivially_destructible_v<Payload> ? nullptr : &destroy_payload<Payload>,
            .target = target
        });
    }

    static void execute_create(void* payload, target_ref target, execution_context& context);
    static void execute_destroy(void* payload, target_ref target, execution_context& context);

    template <typename Component>
    static void execute_add(void* payload, target_ref target, execution_context& context)
    {
        Component& value{*std::launder(static_cast<Component*>(payload))};
        context.target.add<Component>(target.handle, std::move(value));
    }

    template <typename Component>
    static void execute_set(void* payload, target_ref target, execution_context& context)
    {
        Component& value{*std::launder(static_cast<Component*>(payload))};
        context.target.set<Component>(target.handle, std::move(value));
    }

    template <typename Component>
    static void execute_remove([[maybe_unused]] void* payload, target_ref target, execution_context& context)
    {
        context.target.remove<Component>(target.handle);
    }

    template <typename Component>
    static void execute_add_pending(void* payload, target_ref target, execution_context& context)
    {
        Component& value{*std::launder(static_cast<Component*>(payload))};
        context.target.add<Component>(context.created_entities[target.slot], std::move(value));
    }

    template <typename Component>
    static void execute_set_pending(void* payload, target_ref target, execution_context& context)
    {
        Component& value{*std::launder(static_cast<Component*>(payload))};
        context.target.set<Component>(context.created_entities[target.slot], std::move(value));
    }

    template <typename Function>
    static void execute_defer(void* payload, [[maybe_unused]] target_ref target, execution_context& context)
    {
        Function& callback{*std::launder(static_cast<Function*>(payload))};
        std::invoke(callback, context.target);
    }

    static constexpr std::size_t default_chunk_size{4096};

    std::vector<chunk> chunks_;
    std::vector<command_entry> entries_;
    std::size_t pending_create_count_;
};
} // namespace nori::ecs
