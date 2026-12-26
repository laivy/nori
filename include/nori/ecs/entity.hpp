#pragma once
#include <nori/core/handle.hpp>

namespace nori::ecs::detail
{
struct entity_tag;
} // namespace nori::ecs::detail

namespace nori::ecs
{
using entity = core::basic_handle<detail::entity_tag>;
} // namespace nori::ecs
