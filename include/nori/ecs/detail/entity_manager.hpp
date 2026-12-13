#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <nori/ecs/entity.hpp>

namespace nori::ecs::detail
{
class entity_manager
{
public:
    entity_manager();

    entity allocate();
    void deallocate(std::uint32_t index);
    void clear();

    bool is_valid(entity handle) const;
    std::size_t alive_count() const;
    entity make_handle(std::uint32_t index) const;

private:
    struct slot
    {
        std::uint32_t generation;
        std::uint32_t state;
    };

    std::uint32_t allocate_slot();

    static constexpr std::uint32_t alive_state{std::numeric_limits<std::uint32_t>::max()};
    static constexpr std::uint32_t retired_state{alive_state - 1};
    static constexpr std::uint32_t max_slot_count{retired_state};
    static constexpr std::uint32_t invalid_index{alive_state};

    std::vector<slot> slots_;
    std::uint32_t free_head_;
    std::size_t alive_count_;
};
} // namespace nori::ecs::detail
