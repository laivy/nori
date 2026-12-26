#pragma once
#include <cstddef>
#include <filesystem>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>

namespace nori::resource
{
bool is_valid_property_name(std::string_view name);

class path
{
public:
    path() = default;
    path(const char* value);
    path(std::string_view value);
    path(std::string value);
    explicit path(const std::filesystem::path& value);

    path operator/(const path& rhs) const;
    bool operator==(const path&) const = default;
    auto operator<=>(const path&) const = default;

    bool empty() const;
    bool has_file_path() const;
    bool has_subpath() const;

    std::string string() const;
    std::string_view string_view() const;
    std::filesystem::path file_path() const;
    std::string_view subpath() const;

    static constexpr std::string_view extension{".nori"};
    static constexpr char separator{'/'};
    static constexpr std::string_view subpath_delimiter{"::"};

private:
    std::string value_;
};

class subpath_iterator
{
public:
    using value_type = std::string_view;
    using difference_type = std::ptrdiff_t;
    using reference = value_type;
    using pointer = void;
    using iterator_category = std::input_iterator_tag;
    using iterator_concept = std::input_iterator_tag;

    subpath_iterator();
    explicit subpath_iterator(const path& value);

    value_type operator*() const;
    subpath_iterator& operator++();
    subpath_iterator operator++(int);
    bool operator==(const subpath_iterator& rhs) const;

private:
    std::string value_;
    std::size_t offset_;
};

subpath_iterator begin(subpath_iterator it);
subpath_iterator end(const subpath_iterator& it);
} // namespace nori::resource

namespace std
{
template <>
struct hash<nori::resource::path>
{
    std::size_t operator()(const nori::resource::path& value) const
    {
        return std::hash<std::string_view>{}(value.string_view());
    }
};
} // namespace std
