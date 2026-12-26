#pragma once
#include <nori/core/handle.hpp>

namespace nori::graphics::detail
{
struct compute_pass_tag;
} // namespace nori::graphics::detail

namespace nori::graphics
{
using compute_pass_handle = core::basic_handle<detail::compute_pass_tag>;
} // namespace nori::graphics
