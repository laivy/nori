#pragma once
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace nori::core
{
template <typename T, typename Base = void>
class rtti;

class type_info
{
    template <typename T, typename Base>
    friend class rtti;

public:
    type_info(const type_info&) = delete;
    type_info(type_info&&) = delete;
    type_info& operator=(const type_info&) = delete;
    type_info& operator=(type_info&&) = delete;

    constexpr const type_info* parent() const
    {
        return parent_;
    }

    constexpr bool operator==(const type_info& other) const
    {
        return this == &other;
    }

    constexpr bool is_a(const type_info& target) const
    {
        for (const type_info* current{this}; current; current = current->parent_)
        {
            if (*current == target)
            {
                return true;
            }
        }
        return false;
    }

private:
    explicit constexpr type_info(const type_info* parent) :
        parent_{parent}
    {
    }

    const type_info* parent_;
};

template <typename T>
concept rtti_type = std::same_as<T, std::remove_cvref_t<T>> && requires(const T& value) {
    typename T::rtti_registered_type;
    requires std::same_as<T, typename T::rtti_registered_type>;
    { T::static_type() } -> std::same_as<const type_info&>;
    { value.type() } -> std::same_as<const type_info&>;
};

template <typename T>
class rtti<T, void>
{
public:
    using rtti_registered_type = T;

    virtual ~rtti() = default;

    static constexpr const type_info& static_type()
    {
        return type_;
    }

    virtual const type_info& type() const
    {
        return static_type();
    }

    template <rtti_type U>
    bool is_a() const
    {
        return type().is_a(U::static_type());
    }

private:
    static inline constinit type_info type_{nullptr};
};

template <typename T, typename Base>
class rtti : public Base
{
    static_assert(rtti_type<Base>);

public:
    using rtti_registered_type = T;
    using Base::Base;

    static constexpr const type_info& static_type()
    {
        return type_;
    }

    const type_info& type() const override
    {
        return static_type();
    }

private:
    static inline constinit type_info type_{&Base::static_type()};
};

template <rtti_type T, typename U>
requires(std::derived_from<std::remove_const_t<U>, T> || (rtti_type<std::remove_const_t<U>> && std::derived_from<T, std::remove_const_t<U>>)) && requires(U* value) {
    static_cast<std::conditional_t<std::is_const_v<U>, const T, T>*>(value);
}
auto cast(U* value) -> std::conditional_t<std::is_const_v<U>, const T, T>*
{
    using result_type = std::conditional_t<std::is_const_v<U>, const T, T>;

    if constexpr (std::derived_from<std::remove_const_t<U>, T>)
    {
        return static_cast<result_type*>(value);
    }
    else
    {
        if (!value || !value->type().is_a(T::static_type()))
        {
            return nullptr;
        }
        return static_cast<result_type*>(value);
    }
}

template <rtti_type T>
T* cast(std::nullptr_t)
{
    return nullptr;
}
} // namespace nori::core
