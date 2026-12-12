#pragma once
#include <expected>
#include <string>

#include <nlohmann/json.hpp>

namespace nori::cli
{
enum class error_code
{
    invalid_request,
    unknown_method,
    invalid_argument,
    not_found,
    already_exists,
    type_mismatch,
    io_error,
    partial_failure,
    invalid_format,
    unsupported_format,
    unsupported_platform,
    internal_error
};

struct error
{
    error_code code;
    std::string diagnostics;
};

template <class T>
using result = std::expected<T, error>;

[[nodiscard]] result<nlohmann::ordered_json> execute(const nlohmann::json& request);
[[nodiscard]] std::string serialize_response(result<nlohmann::ordered_json> value);

int run();
} // namespace nori::cli
