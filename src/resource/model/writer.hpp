#pragma once
#include <nori/resource/error_code.hpp>
#include <nori/resource/handle.hpp>
#include <nori/resource/model.hpp>

namespace nori::resource
{
class hierarchy;
} // namespace nori::resource

namespace nori::resource::model_codec
{
result<void> write(hierarchy& hier, detail::node_handle target, const model& value);
result<void> write(hierarchy& hier, detail::node_handle target, model&& value);
} // namespace nori::resource::model_codec
