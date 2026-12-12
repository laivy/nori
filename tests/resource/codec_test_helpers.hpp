#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "resource_test_helpers.hpp"

namespace
{
using fixture_value = std::variant<nori::resource::empty_t, bool, std::int32_t, std::int64_t, float, std::string, nori::resource::image, nori::resource::binary>;

struct fixture_property
{
    std::uint32_t depth;
    std::string name;
    fixture_value value;
};

inline nori::resource::result<void> save_fixture(const std::filesystem::path& file, std::span<const fixture_property> properties)
{
    if (const auto existing{nori::resource::find(nori::resource::path{file})})
    {
        nori::resource::remove(*existing);
    }
    const nori::resource::handle root{nori::resource::create_root()};
    std::vector<nori::resource::handle> parents{root};
    for (const auto& property : properties)
    {
        parents.resize(property.depth + 1);
        const nori::resource::handle child{std::visit([&property, &parents](const auto& value)
        {
            return nori::resource::create(parents.back(), property.name, value);
        }, property.value)};
        if (!child)
        {
            nori::resource::remove(root);
            return std::unexpected{nori::resource::error_code::name_conflict};
        }
        parents.push_back(child);
    }
    const auto res{nori::resource::save_as(root, file)};
    nori::resource::remove(root);
    return res;
}

template <nori::resource::gettable T>
nori::resource::result<fixture_value> read_fixture_as(nori::resource::handle target)
{
    if (auto res{nori::resource::get<T>(target)})
    {
        return fixture_value{std::move(*res)};
    }
    else
    {
        return std::unexpected{res.error()};
    }
}

inline nori::resource::result<fixture_value> read_fixture_value(nori::resource::handle target)
{
    switch (nori::resource::type_of(target))
    {
    case nori::resource::property_type::empty:
    {
        if (const auto res{nori::resource::load(target)}; !res)
        {
            return std::unexpected{res.error()};
        }
        return nori::resource::empty_t{};
    }
    case nori::resource::property_type::boolean:
    {
        return read_fixture_as<bool>(target);
    }
    case nori::resource::property_type::int32:
    {
        return read_fixture_as<std::int32_t>(target);
    }
    case nori::resource::property_type::int64:
    {
        return read_fixture_as<std::int64_t>(target);
    }
    case nori::resource::property_type::float32:
    {
        return read_fixture_as<float>(target);
    }
    case nori::resource::property_type::string:
    {
        return read_fixture_as<std::string>(target);
    }
    case nori::resource::property_type::image:
    {
        return read_fixture_as<nori::resource::image>(target);
    }
    case nori::resource::property_type::binary:
    {
        return read_fixture_as<nori::resource::binary>(target);
    }
    default:
        return std::unexpected{nori::resource::error_code::invalid_format};
    }
}

inline std::vector<char> file_bytes(const std::filesystem::path& file)
{
    std::ifstream input{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
}
} // namespace
