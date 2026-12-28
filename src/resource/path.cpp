#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include <nori/core/encoding.hpp>
#include <nori/resource/path.hpp>

namespace
{
std::string normalize_file_path(std::string_view value)
{
    std::string result{value};
    std::ranges::replace(result, '\\', '/');
    return result;
}
} // namespace

namespace nori::resource
{
bool is_valid_property_name(std::string_view name)
{
    return !name.empty() &&
        name.size() <= std::numeric_limits<std::uint16_t>::max() &&
        name != "." &&
        name != ".." &&
        !name.contains('\0') &&
        !name.contains(path::separator) &&
        !name.contains(path::subpath_delimiter) &&
        !name.ends_with(path::extension);
}

path::path(const char* value) :
    value_{value ? value : ""}
{
}

path::path(std::string_view value) :
    value_{value}
{
}

path::path(std::string value) :
    value_{std::move(value)}
{
}

path::path(const std::filesystem::path& value) :
    value_{core::path_to_utf8(value)}
{
}

path path::operator/(const path& rhs) const
{
    if (empty())
    {
        return rhs;
    }
    if (rhs.empty() || rhs.has_file_path())
    {
        return rhs.empty() ? *this : rhs;
    }

    std::string combined{value_};
    if (has_file_path() && value_.find(subpath_delimiter) == std::string_view::npos)
    {
        combined.append(subpath_delimiter);
    }
    else if (!combined.ends_with(separator) && !combined.ends_with(subpath_delimiter))
    {
        combined.push_back(separator);
    }
    combined.append(rhs.value_);
    return path{std::move(combined)};
}

bool path::empty() const
{
    return value_.empty();
}

bool path::has_file_path() const
{
    const std::string_view value{value_};
    return value.find(subpath_delimiter) != std::string_view::npos || value.ends_with(extension);
}

bool path::has_subpath() const
{
    return !subpath().empty();
}

std::string path::string() const
{
    return value_;
}

std::string_view path::string_view() const
{
    return value_;
}

std::filesystem::path path::file_path() const
{
    if (!has_file_path())
    {
        return {};
    }

    const std::string_view value{value_};
    const std::size_t delimiter_pos{value.find(subpath_delimiter)};
    const std::string_view file{value.substr(0, delimiter_pos)};
    return core::utf8_to_path(normalize_file_path(file));
}

std::string_view path::subpath() const
{
    const std::string_view value{value_};
    if (const std::size_t delimiter_pos{value.find(subpath_delimiter)}; delimiter_pos != std::string_view::npos)
    {
        return value.substr(delimiter_pos + subpath_delimiter.size());
    }
    return value.ends_with(extension) ? std::string_view{} : value;
}

subpath_iterator::subpath_iterator() :
    offset_{std::string_view::npos}
{
}

subpath_iterator::subpath_iterator(const path& value) :
    value_{value.subpath()},
    offset_{value_.empty() ? std::string_view::npos : 0}
{
}

subpath_iterator::value_type subpath_iterator::operator*() const
{
    const std::string_view text{value_};
    const std::size_t next{text.find(path::separator, offset_)};
    return text.substr(offset_, next == std::string_view::npos ? next : next - offset_);
}

subpath_iterator& subpath_iterator::operator++()
{
    const std::size_t next{value_.find(path::separator, offset_)};
    offset_ = next == std::string_view::npos ? next : next + 1;
    return *this;
}

subpath_iterator subpath_iterator::operator++(int)
{
    subpath_iterator previous{*this};
    ++*this;
    return previous;
}

bool subpath_iterator::operator==(const subpath_iterator& rhs) const
{
    return offset_ == rhs.offset_ && (offset_ == std::string_view::npos || value_ == rhs.value_);
}

subpath_iterator begin(subpath_iterator it)
{
    return it;
}

subpath_iterator end(const subpath_iterator&)
{
    return {};
}
} // namespace nori::resource
