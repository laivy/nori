#pragma once
#include <nori/core/handle.hpp>

namespace nori::platform::detail
{
struct window_tag;
} // namespace nori::platform::detail

namespace nori::platform
{
using window_handle = core::basic_handle<detail::window_tag>;
} // namespace nori::platform
