#pragma once
#include <expected>
#include <string>
#include <utility>

#include <nori/asset/error_code.hpp>

namespace nori::asset
{
inline std::unexpected<error> fail(error_code code, std::string diagnostics = {})
{
    return std::unexpected{error{.code = code, .diagnostics = std::move(diagnostics)}};
}
} // namespace nori::asset
