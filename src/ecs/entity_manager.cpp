#include <limits>

#include <nori/ecs/detail/entity_manager.hpp>

namespace nori::ecs::detail
{
entity_manager::entity_manager() :
    slots_{slot{.generation = 0, .state = retired_state}},
    free_head_{0},
    alive_count_{0}
{
}

entity entity_manager::allocate()
{
    std::uint32_t index{0};
    if (free_head_ != 0)
    {
        index = free_head_;
        free_head_ = slots_[index].state;
        slots_[index].state = alive_state;
    }
    else
    {
        if (slots_.size() >= max_slot_count)
        {
            return {};
        }

        index = static_cast<std::uint32_t>(slots_.size());
        slots_.push_back(slot{
            .generation = 1,
            .state = alive_state
        });
    }

    ++alive_count_;
    return make_handle(index);
}

void entity_manager::deallocate(std::uint32_t index)
{
    if (index == 0 || index >= slots_.size())
    {
        return;
    }

    slot& record{slots_[index]};
    if (record.state != alive_state)
    {
        return;
    }

    --alive_count_;
    if (record.generation == std::numeric_limits<std::uint32_t>::max())
    {
        record.state = retired_state;
        return;
    }

    ++record.generation;
    record.state = free_head_;
    free_head_ = index;
}

void entity_manager::clear()
{
    for (std::size_t i{slots_.size()}; i > 1; --i)
    {
        deallocate(static_cast<std::uint32_t>(i - 1));
    }
}

bool entity_manager::is_valid(entity handle) const
{
    if (handle.index == 0 || handle.index >= slots_.size())
    {
        return false;
    }

    const slot& record{slots_[handle.index]};
    return record.state == alive_state && record.generation == handle.generation;
}

std::size_t entity_manager::alive_count() const
{
    return alive_count_;
}

entity entity_manager::make_handle(std::uint32_t index) const
{
    return entity{.index = index, .generation = slots_[index].generation};
}
} // namespace nori::ecs::detail
