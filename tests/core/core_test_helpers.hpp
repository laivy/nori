#pragma once

#include <functional>
#include <utility>
#include <vector>

#include <nori/core/handle.hpp>

namespace
{
class callback_target
{
public:
    callback_target();
    int increment(int amount);
    int value() const;

private:
    int value_;
};

inline callback_target::callback_target() :
    value_{0}
{
}

inline int callback_target::increment(int amount)
{
    value_ += amount;
    return value_;
}

inline int callback_target::value() const
{
    return value_;
}

class destructor_action
{
public:
    explicit destructor_action(std::move_only_function<void()> func);
    ~destructor_action();

private:
    std::move_only_function<void()> func_;
};

inline destructor_action::destructor_action(std::move_only_function<void()> func) :
    func_{std::move(func)}
{
}

inline destructor_action::~destructor_action()
{
    func_();
}

inline int double_value(int value)
{
    return value * 2;
}

struct test_handle_tag;
using test_handle = nori::core::basic_handle<test_handle_tag>;

struct handle_deleter
{
    void operator()(test_handle value) const
    {
        destroyed->push_back(value);
    }

    std::vector<test_handle>* destroyed;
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
