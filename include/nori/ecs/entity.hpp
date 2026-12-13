#pragma once
#include <nori/core/handle.hpp>

namespace nori::ecs
{
struct entity_tag;
using entity = core::basic_handle<entity_tag>;
} // namespace nori::ecs
