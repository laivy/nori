#pragma once
#include <utility>

#include "common.hpp"

namespace nori::cli::command
{
template <resource::gettable T>
result<T> read_property(resource::handle handle)
{
    auto res{resource::get<T>(handle)};
    if (!res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    return std::move(*res);
}

result<nlohmann::ordered_json> to_json(resource::handle handle);
} // namespace nori::cli::command
