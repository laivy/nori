#pragma once

#include <utility>
#include <vector>

#include <nori/core/handle.hpp>

namespace
{
struct test_handle_tag;
using test_handle = nori::core::basic_handle<test_handle_tag>;

struct handle_deleter
{
    std::vector<test_handle>* destroyed;

    void operator()(test_handle value) const
    {
        destroyed->push_back(value);
    }
};

struct potentially_throwing_move_deleter
{
    potentially_throwing_move_deleter() = default;

    potentially_throwing_move_deleter(potentially_throwing_move_deleter&&) noexcept(false)
    {
    }

    potentially_throwing_move_deleter& operator=(potentially_throwing_move_deleter&&) noexcept(false)
    {
        return *this;
    }

    void operator()(test_handle) const
    {
    }
};
} // namespace
