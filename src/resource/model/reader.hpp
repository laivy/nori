#pragma once
#include <nori/resource/error_code.hpp>
#include <nori/resource/handle.hpp>
#include <nori/resource/model.hpp>

namespace nori::resource
{
class context;
} // namespace nori::resource

namespace nori::resource::model_codec
{
result<model> read(context& ctx, handle target);
} // namespace nori::resource::model_codec
