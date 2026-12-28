#pragma once
#include <cstdint>
#include <optional>

#include <nori/core/handle.hpp>

namespace nori::audio
{
class context;
} // namespace nori::audio

namespace nori::audio::detail
{
struct bus_tag;

struct bus_deleter
{
    void operator()(core::basic_handle<bus_tag> handle) const;

    context* owner;
};
} // namespace nori::audio::detail

namespace nori::audio
{
using bus_handle = core::basic_handle<detail::bus_tag>;
using unique_bus_handle = core::unique_handle<bus_handle, detail::bus_deleter>;

inline constexpr std::uint32_t max_bus_depth{16};

struct bus_desc
{
    bus_handle parent;
    std::optional<float> volume;
    bool muted;
};
} // namespace nori::audio
