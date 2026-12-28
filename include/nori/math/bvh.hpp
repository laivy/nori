#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

#include <nori/core/handle.hpp>
#include <nori/core/slot_map.hpp>
#include <nori/math/geometry.hpp>
#include <nori/math/intersection.hpp>

namespace nori::math
{
template <typename T, std::size_t Dimensions>
requires(Dimensions == 2 || Dimensions == 3)
class basic_bvh
{
public:
    using handle = core::basic_handle<basic_bvh>;
    using bounds_type = std::conditional_t<Dimensions == 2, aabb2, aabb3>;
    using ray_type = std::conditional_t<Dimensions == 2, ray2, ray3>;
    using ray_hit_type = std::conditional_t<Dimensions == 2, ray_hit2, ray_hit3>;

    explicit basic_bvh(float margin = 0.1f) :
        root_{null_node},
        free_node_{null_node},
        margin_{(margin > 0.0f && std::isfinite(margin)) ? margin : 0.0f}
    {
    }

    handle insert(const T& value, const bounds_type& bounds)
    requires std::copy_constructible<T>
    {
        return emplace_entry(bounds, value);
    }

    handle insert(T&& value, const bounds_type& bounds)
    requires std::move_constructible<T>
    {
        return emplace_entry(bounds, std::move(value));
    }

    bool update(handle h, const bounds_type& bounds)
    {
        if (!entries_.contains(h) || !is_valid(bounds))
        {
            return false;
        }

        entry& item{entries_[h]};
        const std::uint32_t leaf{item.node_index};
        const bounds_type& node_bounds{nodes_[leaf].bounds};
        const bounds_type inflated{inflate(bounds, margin_)};

        if (math::contains(node_bounds, bounds))
        {
            const bool keep_bounds{margin_ == 0.0f ? (node_bounds == bounds) : (surface_area(node_bounds) <= 4.0f * surface_area(inflated))};
            if (keep_bounds)
            {
                item.bounds = bounds;
                return true;
            }
        }

        remove_leaf(leaf);
        item.bounds = bounds;
        nodes_[leaf].bounds = inflated;
        nodes_[leaf].height = 0;
        insert_leaf(leaf);
        return true;
    }

    bool remove(handle h)
    {
        if (!entries_.contains(h))
        {
            return false;
        }

        const std::uint32_t leaf{entries_[h].node_index};
        remove_leaf(leaf);
        free_node(leaf);
        entries_.erase(h);
        return true;
    }

    void clear()
    {
        entries_.clear();
        nodes_.clear();
        root_ = null_node;
        free_node_ = null_node;
    }

    bool contains(handle h) const
    {
        return entries_.contains(h);
    }

    auto find(this auto& self, handle h)
    {
        return self.entries_.contains(h) ? &self.entries_[h].value : nullptr;
    }

    std::optional<bounds_type> bounds(handle h) const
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
    void query(const bounds_type& area, Callback&& callback) const
    {
        if (!is_valid(area))
        {
            return;
        }
        query_volume(area, callback);
    }

    template <typename Callback>
    requires(Dimensions == 3 && std::invocable<Callback&, const T&>)
    void query(const frustum& volume, Callback&& callback) const
    {
        query_volume(volume, callback);
    }

    template <typename Callback>
    requires(std::invocable<Callback&, const T&, const ray_hit_type&> || std::invocable<Callback&, const T&>)
    void raycast(const ray_type& ray, float max_distance, Callback&& callback) const
    {
        if (root_ == null_node || max_distance < 0.0f || std::isnan(max_distance) || length_squared(ray.direction) == 0.0f)
        {
            return;
        }

        traversal_stack stack;
        stack.push(root_);
        while (!stack.empty())
        {
            const node& current{nodes_[stack.pop()]};
            if (!math::raycast(ray, current.bounds, max_distance).has_value())
            {
                continue;
            }
            if (current.is_leaf())
            {
                const entry& item{entries_[current.entry_handle]};
                if (const std::optional<ray_hit_type> hit{math::raycast(ray, item.bounds, max_distance)})
                {
                    if (!invoke_ray_callback(callback, item.value, *hit))
                    {
                        return;
                    }
                }
            }
            else
            {
                stack.push(current.left);
                stack.push(current.right);
            }
        }
    }

    template <typename Callback>
    requires(std::invocable<Callback&, const T&, const ray_hit_type&> || std::invocable<Callback&, const T&>)
    void raycast(const ray_type& ray, Callback&& callback) const
    {
        raycast(ray, std::numeric_limits<float>::infinity(), std::forward<Callback>(callback));
    }

private:
    struct entry
    {
        T value;
        bounds_type bounds;
        std::uint32_t node_index;
    };

    struct node
    {
        bool is_leaf() const
        {
            return left == null_node;
        }

        bounds_type bounds;
        handle entry_handle;
        std::uint32_t parent;
        std::uint32_t left;
        std::uint32_t right;
        std::int32_t height;
    };

    class traversal_stack
    {
    public:
        traversal_stack() :
            count_{0}
        {
        }

        bool empty() const
        {
            return count_ == 0 && overflow_.empty();
        }

        void push(std::uint32_t index)
        {
            if (count_ < inline_nodes_.size())
            {
                inline_nodes_[count_++] = index;
            }
            else
            {
                overflow_.push_back(index);
            }
        }

        std::uint32_t pop()
        {
            if (!overflow_.empty())
            {
                const std::uint32_t index{overflow_.back()};
                overflow_.pop_back();
                return index;
            }
            return inline_nodes_[--count_];
        }

    private:
        std::array<std::uint32_t, 64> inline_nodes_;
        std::size_t count_;
        std::vector<std::uint32_t> overflow_;
    };

    template <typename Callback>
    static bool invoke_value_callback(Callback& callback, const T& value)
    {
        if constexpr (std::is_convertible_v<std::invoke_result_t<Callback&, const T&>, bool>)
        {
            return static_cast<bool>(callback(value));
        }
        else
        {
            callback(value);
            return true;
        }
    }

    template <typename Callback>
    static bool invoke_ray_callback(Callback& callback, const T& value, const ray_hit_type& hit)
    {
        if constexpr (std::invocable<Callback&, const T&, const ray_hit_type&>)
        {
            if constexpr (std::is_convertible_v<std::invoke_result_t<Callback&, const T&, const ray_hit_type&>, bool>)
            {
                return static_cast<bool>(callback(value, hit));
            }
            else
            {
                callback(value, hit);
                return true;
            }
        }
        else
        {
            return invoke_value_callback(callback, value);
        }
    }

    static constexpr float surface_area(const bounds_type& box)
    {
        const std::conditional_t<Dimensions == 2, vec2, vec3> extent{math::size(box)};
        if constexpr (Dimensions == 2)
        {
            return 2.0f * (extent.x + extent.y);
        }
        else
        {
            return 2.0f * (extent.x * extent.y + extent.y * extent.z + extent.z * extent.x);
        }
    }

    template <typename Volume, typename Callback>
    void query_volume(const Volume& volume, Callback& callback) const
    {
        if (root_ == null_node)
        {
            return;
        }

        traversal_stack stack;
        stack.push(root_);
        while (!stack.empty())
        {
            const node& current{nodes_[stack.pop()]};
            if (!intersects(volume, current.bounds))
            {
                continue;
            }
            if (current.is_leaf())
            {
                const entry& item{entries_[current.entry_handle]};
                if (intersects(volume, item.bounds) && !invoke_value_callback(callback, item.value))
                {
                    return;
                }
            }
            else
            {
                stack.push(current.left);
                stack.push(current.right);
            }
        }
    }

    template <typename... Args>
    handle emplace_entry(const bounds_type& bounds, Args&&... args)
    {
        if (!is_valid(bounds))
        {
            return {};
        }

        const std::uint32_t leaf{allocate_node()};
        const handle h{entries_.emplace(entry{T{std::forward<Args>(args)...}, bounds, leaf})};
        nodes_[leaf].bounds = inflate(bounds, margin_);
        nodes_[leaf].entry_handle = h;
        insert_leaf(leaf);
        return h;
    }

    std::uint32_t allocate_node()
    {
        if (free_node_ != null_node)
        {
            const std::uint32_t index{free_node_};
            free_node_ = nodes_[index].parent;
            nodes_[index].parent = null_node;
            nodes_[index].left = null_node;
            nodes_[index].right = null_node;
            nodes_[index].height = 0;
            nodes_[index].entry_handle = {};
            return index;
        }

        const std::uint32_t index{static_cast<std::uint32_t>(nodes_.size())};
        nodes_.push_back(node{
            .bounds = {},
            .entry_handle = {},
            .parent = null_node,
            .left = null_node,
            .right = null_node,
            .height = 0
        });
        return index;
    }

    void free_node(std::uint32_t index)
    {
        nodes_[index].parent = free_node_;
        nodes_[index].left = null_node;
        nodes_[index].right = null_node;
        nodes_[index].height = -1;
        nodes_[index].entry_handle = {};
        free_node_ = index;
    }

    void insert_leaf(std::uint32_t leaf)
    {
        if (root_ == null_node)
        {
            root_ = leaf;
            nodes_[leaf].parent = null_node;
            return;
        }

        const bounds_type leaf_bounds{nodes_[leaf].bounds};
        std::uint32_t index{root_};
        while (!nodes_[index].is_leaf())
        {
            const std::uint32_t left{nodes_[index].left};
            const std::uint32_t right{nodes_[index].right};
            const float area{surface_area(nodes_[index].bounds)};
            const bounds_type combined_bounds{merge(nodes_[index].bounds, leaf_bounds)};
            const float combined_area{surface_area(combined_bounds)};
            const float cost{2.0f * combined_area};
            const float inheritance_cost{2.0f * (combined_area - area)};

            const auto child_cost = [&](std::uint32_t child)
            {
                const bounds_type merged{merge(leaf_bounds, nodes_[child].bounds)};
                if (nodes_[child].is_leaf())
                {
                    return surface_area(merged) + inheritance_cost;
                }
                return (surface_area(merged) - surface_area(nodes_[child].bounds)) + inheritance_cost;
            };

            const float left_cost{child_cost(left)};
            const float right_cost{child_cost(right)};
            if (cost < left_cost && cost < right_cost)
            {
                break;
            }
            index = left_cost < right_cost ? left : right;
        }

        const std::uint32_t sibling{index};
        const std::uint32_t old_parent{nodes_[sibling].parent};
        const std::uint32_t new_parent{allocate_node()};
        nodes_[new_parent].parent = old_parent;
        nodes_[new_parent].bounds = merge(leaf_bounds, nodes_[sibling].bounds);
        nodes_[new_parent].height = nodes_[sibling].height + 1;
        nodes_[new_parent].left = sibling;
        nodes_[new_parent].right = leaf;
        nodes_[sibling].parent = new_parent;
        nodes_[leaf].parent = new_parent;

        replace_child(old_parent, sibling, new_parent);
        refit_ancestors(nodes_[leaf].parent);
    }

    void replace_child(std::uint32_t parent, std::uint32_t old_child, std::uint32_t new_child)
    {
        if (parent != null_node)
        {
            if (nodes_[parent].left == old_child)
            {
                nodes_[parent].left = new_child;
            }
            else
            {
                nodes_[parent].right = new_child;
            }
        }
        else
        {
            root_ = new_child;
        }
    }

    void refit_node(std::uint32_t index)
    {
        const std::uint32_t left{nodes_[index].left};
        const std::uint32_t right{nodes_[index].right};
        nodes_[index].height = 1 + std::max(nodes_[left].height, nodes_[right].height);
        nodes_[index].bounds = merge(nodes_[left].bounds, nodes_[right].bounds);
    }

    void remove_leaf(std::uint32_t leaf)
    {
        if (leaf == root_)
        {
            root_ = null_node;
            return;
        }

        const std::uint32_t parent{nodes_[leaf].parent};
        const std::uint32_t grandparent{nodes_[parent].parent};
        const std::uint32_t sibling{nodes_[parent].left == leaf ? nodes_[parent].right : nodes_[parent].left};

        replace_child(grandparent, parent, sibling);
        nodes_[sibling].parent = grandparent;
        free_node(parent);
        if (grandparent != null_node)
        {
            refit_ancestors(grandparent);
        }
    }

    void refit_ancestors(std::uint32_t index)
    {
        while (index != null_node)
        {
            index = balance(index);
            refit_node(index);
            index = nodes_[index].parent;
        }
    }

    std::uint32_t balance(std::uint32_t index_a)
    {
        if (nodes_[index_a].is_leaf() || nodes_[index_a].height < 2)
        {
            return index_a;
        }

        const std::int32_t height_diff{nodes_[nodes_[index_a].right].height - nodes_[nodes_[index_a].left].height};
        if (height_diff <= 1 && height_diff >= -1)
        {
            return index_a;
        }

        std::uint32_t node::* const heavy_slot{height_diff > 1 ? &node::right : &node::left};
        const std::uint32_t heavy{nodes_[index_a].*heavy_slot};
        std::uint32_t higher{nodes_[heavy].left};
        std::uint32_t lower{nodes_[heavy].right};
        if (nodes_[higher].height <= nodes_[lower].height)
        {
            std::swap(higher, lower);
        }

        const std::uint32_t parent{nodes_[index_a].parent};
        nodes_[heavy].left = index_a;
        nodes_[heavy].right = higher;
        nodes_[heavy].parent = parent;
        nodes_[index_a].parent = heavy;
        nodes_[index_a].*heavy_slot = lower;
        nodes_[lower].parent = index_a;
        replace_child(parent, index_a, heavy);
        refit_node(index_a);
        refit_node(heavy);
        return heavy;
    }

    static constexpr std::uint32_t null_node{std::numeric_limits<std::uint32_t>::max()};

    core::slot_map<handle, entry> entries_;
    std::vector<node> nodes_;
    std::uint32_t root_;
    std::uint32_t free_node_;
    float margin_;
};

template <typename T>
using bvh2 = basic_bvh<T, 2>;

template <typename T>
using bvh3 = basic_bvh<T, 3>;
} // namespace nori::math
