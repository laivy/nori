#pragma once
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nori/core/handle.hpp>
#include <nori/core/hash.hpp>
#include <nori/core/slot_map.hpp>
#include <nori/math/geometry.hpp>
#include <nori/math/intersection.hpp>

namespace nori::math
{
template <typename T>
class hash_grid2
{
public:
    using handle = core::basic_handle<hash_grid2>;

    explicit hash_grid2(float cell_size = 16.0f) :
        cell_size_{(cell_size > 0.0f && std::isfinite(cell_size)) ? cell_size : 1.0f},
        inv_cell_size_{1.0f / cell_size_},
        query_stamp_{0},
        active_query_depth_{0}
    {
    }

    float cell_size() const
    {
        return cell_size_;
    }

    handle insert(const T& value, const aabb2& bounds)
    requires std::copy_constructible<T>
    {
        return emplace_entry(bounds, value);
    }

    handle insert(T&& value, const aabb2& bounds)
    requires std::move_constructible<T>
    {
        return emplace_entry(bounds, std::move(value));
    }

    handle insert(const T& value, vec2 position)
    requires std::copy_constructible<T>
    {
        return insert(value, aabb2{position, position});
    }

    handle insert(T&& value, vec2 position)
    requires std::move_constructible<T>
    {
        return insert(std::move(value), aabb2{position, position});
    }

    bool update(handle h, const aabb2& bounds)
    {
        if (!entries_.contains(h) || !is_valid(bounds))
        {
            return false;
        }

        entry& item{entries_[h]};
        const cell_coord new_min{cell_of(bounds.min)};
        const cell_coord new_max{cell_of(bounds.max)};
        item.bounds = bounds;

        if (item.min_cell == new_min && item.max_cell == new_max)
        {
            return true;
        }

        remove_from_cells(h, item.min_cell, item.max_cell);
        item.min_cell = new_min;
        item.max_cell = new_max;
        insert_into_cells(h, new_min, new_max);
        return true;
    }

    bool update(handle h, vec2 position)
    {
        return update(h, aabb2{position, position});
    }

    bool remove(handle h)
    {
        if (!entries_.contains(h))
        {
            return false;
        }

        const entry& item{entries_[h]};
        remove_from_cells(h, item.min_cell, item.max_cell);
        entries_.erase(h);
        return true;
    }

    void clear()
    {
        entries_.clear();
        cells_.clear();
    }

    bool contains(handle h) const
    {
        return entries_.contains(h);
    }

    T* find(handle h)
    {
        return entries_.contains(h) ? &entries_[h].value : nullptr;
    }

    const T* find(handle h) const
    {
        return entries_.contains(h) ? &entries_[h].value : nullptr;
    }

    std::optional<aabb2> bounds(handle h) const
    {
        if (!entries_.contains(h))
        {
            return std::nullopt;
        }
        return entries_[h].bounds;
    }

    std::size_t size() const
    {
        return entries_.size();
    }

    bool empty() const
    {
        return entries_.empty();
    }

    template <typename Callback>
    requires std::invocable<Callback&, const T&>
    void query(const aabb2& area, Callback&& callback) const
    {
        if (!is_valid(area) || entries_.empty())
        {
            return;
        }

        query_cells(area, area, callback);
    }

    template <typename Callback>
    requires std::invocable<Callback&, const T&>
    void query(const circle& area, Callback&& callback) const
    {
        if (area.radius < 0.0f || entries_.empty())
        {
            return;
        }

        const vec2 offset{area.radius, area.radius};
        const aabb2 search_box{area.center - offset, area.center + offset};
        query_cells(search_box, area, callback);
    }

private:
    struct cell_coord
    {
        constexpr bool operator==(const cell_coord&) const = default;

        std::int32_t x;
        std::int32_t y;
    };

    struct cell_coord_hash
    {
        std::size_t operator()(cell_coord coord) const noexcept
        {
            std::size_t seed{0};
            core::hash_combine(seed, static_cast<std::size_t>(static_cast<std::uint32_t>(coord.x)));
            core::hash_combine(seed, static_cast<std::size_t>(static_cast<std::uint32_t>(coord.y)));
            return seed;
        }
    };

    struct entry
    {
        T value;
        aabb2 bounds;
        cell_coord min_cell;
        cell_coord max_cell;
        mutable std::uint64_t last_query_stamp;
    };

    class query_depth_guard
    {
    public:
        explicit query_depth_guard(std::uint32_t& depth) :
            depth_{depth}
        {
            ++depth_;
        }

        ~query_depth_guard()
        {
            --depth_;
        }

        query_depth_guard(const query_depth_guard&) = delete;
        query_depth_guard(query_depth_guard&&) = delete;
        query_depth_guard& operator=(const query_depth_guard&) = delete;
        query_depth_guard& operator=(query_depth_guard&&) = delete;

    private:
        std::uint32_t& depth_;
    };

    cell_coord cell_of(vec2 point) const
    {
        return cell_coord{
            static_cast<std::int32_t>(std::floor(point.x * inv_cell_size_)),
            static_cast<std::int32_t>(std::floor(point.y * inv_cell_size_))
        };
    }

    template <typename... Args>
    handle emplace_entry(const aabb2& bounds, Args&&... args)
    {
        if (!is_valid(bounds))
        {
            return {};
        }

        const cell_coord min_cell{cell_of(bounds.min)};
        const cell_coord max_cell{cell_of(bounds.max)};
        const handle h{entries_.emplace(entry{T{std::forward<Args>(args)...}, bounds, min_cell, max_cell, 0})};
        insert_into_cells(h, min_cell, max_cell);
        return h;
    }

    void insert_into_cells(handle h, cell_coord min_cell, cell_coord max_cell)
    {
        for (std::int32_t y{min_cell.y}; y <= max_cell.y; ++y)
        {
            for (std::int32_t x{min_cell.x}; x <= max_cell.x; ++x)
            {
                cells_[cell_coord{x, y}].push_back(h);
            }
        }
    }

    void remove_from_cells(handle h, cell_coord min_cell, cell_coord max_cell)
    {
        for (std::int32_t y{min_cell.y}; y <= max_cell.y; ++y)
        {
            for (std::int32_t x{min_cell.x}; x <= max_cell.x; ++x)
            {
                const auto it{cells_.find(cell_coord{x, y})};
                if (it == cells_.end())
                {
                    continue;
                }

                std::vector<handle>& bucket{it->second};
                for (std::size_t i{0}; i < bucket.size(); ++i)
                {
                    if (bucket[i] == h)
                    {
                        bucket[i] = bucket.back();
                        bucket.pop_back();
                        break;
                    }
                }
                if (bucket.empty())
                {
                    cells_.erase(it);
                }
            }
        }
    }

    std::uint64_t next_query_stamp() const
    {
        if (query_stamp_ == std::numeric_limits<std::uint64_t>::max())
        {
            for (const auto& pair : entries_)
            {
                pair.second.last_query_stamp = 0;
            }
            query_stamp_ = 1;
            return query_stamp_;
        }
        return ++query_stamp_;
    }

    template <typename Shape, typename Callback>
    void query_cells(const aabb2& search_box, const Shape& exact_shape, Callback& callback) const
    {
        const bool use_stamp{active_query_depth_ == 0};
        const std::uint64_t stamp{use_stamp ? next_query_stamp() : 0};
        const query_depth_guard guard{active_query_depth_};
        std::optional<std::unordered_set<std::uint32_t>> visited;
        if (!use_stamp)
        {
            visited.emplace();
        }

        const cell_coord min_cell{cell_of(search_box.min)};
        const cell_coord max_cell{cell_of(search_box.max)};

        for (std::int32_t y{min_cell.y}; y <= max_cell.y; ++y)
        {
            for (std::int32_t x{min_cell.x}; x <= max_cell.x; ++x)
            {
                const auto it{cells_.find(cell_coord{x, y})};
                if (it == cells_.end())
                {
                    continue;
                }

                for (const handle h : it->second)
                {
                    const entry& item{entries_[h]};
                    if (use_stamp)
                    {
                        if (item.last_query_stamp == stamp)
                        {
                            continue;
                        }
                        item.last_query_stamp = stamp;
                    }
                    else if (!visited->insert(h.index).second)
                    {
                        continue;
                    }

                    if (!intersects(exact_shape, item.bounds))
                    {
                        continue;
                    }

                    if constexpr (std::is_convertible_v<std::invoke_result_t<Callback&, const T&>, bool>)
                    {
                        if (!static_cast<bool>(callback(item.value)))
                        {
                            return;
                        }
                    }
                    else
                    {
                        callback(item.value);
                    }
                }
            }
        }
    }

    core::slot_map<handle, entry> entries_;
    std::unordered_map<cell_coord, std::vector<handle>, cell_coord_hash> cells_;
    float cell_size_;
    float inv_cell_size_;
    mutable std::uint64_t query_stamp_;
    mutable std::uint32_t active_query_depth_;
};
} // namespace nori::math
