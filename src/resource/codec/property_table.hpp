#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <span>
#include <vector>

#include <nori/resource/error_code.hpp>
#include <nori/resource/value.hpp>

#include "format.hpp"

namespace nori::resource::codec
{
class property_table
{
public:
    class encoder;

    struct entry
    {
        std::uint32_t name_id;
        std::uint32_t subtree_end;
        property_type type;
        compression_type compression;
        std::array<std::byte, 2> reserved;
        std::array<std::byte, 16> value;
    };

    static property_table decode(std::span<const std::byte> bytes);

    const entry& operator[](std::uint32_t index) const;
    std::uint32_t size() const;

    static constexpr std::size_t entry_size{28};

private:
    std::vector<entry> entries_;
};

class property_table::encoder
{
public:
    entry& operator[](std::uint32_t index);

    result<void> append(entry item, std::uint32_t depth);
    result<void> encode(std::ostream& output);

    std::uint32_t size() const;
    std::uint64_t size_bytes() const;

private:
    std::vector<entry> entries_;
    std::vector<std::uint32_t> ancestors_;
};
} // namespace nori::resource::codec
