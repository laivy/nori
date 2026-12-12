#pragma once
#include <utility>

#include "common.hpp"

namespace nori::cli::command
{
template <resource::gettable T>
[[nodiscard]] result<T> read_property(resource::handle handle)
{
    auto res{resource::get<T>(handle)};
    if (!res)
    {
        return std::unexpected{error{.code = to_error_code(res.error())}};
    }
    return std::move(*res);
}

[[nodiscard]] result<nlohmann::ordered_json> to_json(resource::handle handle);
} // namespace nori::cli::command
