#include <cstdlib>
#include <iostream>
#include <iterator>
#include <print>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "command/command.hpp"
#include "protocol.hpp"

#ifdef _WIN32
#include <Windows.h>
#endif

namespace
{
[[nodiscard]] std::string_view to_string(nori::cli::error_code code) noexcept
{
    switch (code)
    {
    case nori::cli::error_code::invalid_request:
    {
        return "invalid_request";
    }
    case nori::cli::error_code::unknown_method:
    {
        return "unknown_method";
    }
    case nori::cli::error_code::invalid_argument:
    {
        return "invalid_argument";
    }
    case nori::cli::error_code::not_found:
    {
        return "not_found";
    }
    case nori::cli::error_code::already_exists:
    {
        return "already_exists";
    }
    case nori::cli::error_code::type_mismatch:
    {
        return "type_mismatch";
    }
    case nori::cli::error_code::io_error:
    {
        return "io_error";
    }
    case nori::cli::error_code::partial_failure:
    {
        return "partial_failure";
    }
    case nori::cli::error_code::invalid_format:
    {
        return "invalid_format";
    }
    case nori::cli::error_code::unsupported_format:
    {
        return "unsupported_format";
    }
    case nori::cli::error_code::unsupported_platform:
    {
        return "unsupported_platform";
    }
    case nori::cli::error_code::internal_error:
    {
        return "internal_error";
    }
    default:
        std::unreachable();
    }
}

nori::cli::result<nlohmann::ordered_json> execute_input()
{
    if (!nori::resource::initialize())
    {
        return std::unexpected{nori::cli::error{
            .code = nori::cli::error_code::internal_error,
            .diagnostics = "failed to initialize resources"
        }};
    }

    const std::string input{std::istreambuf_iterator<char>{std::cin}, std::istreambuf_iterator<char>{}};
    const nlohmann::json request(nlohmann::json::parse(input, nullptr, false));
    nori::cli::result<nlohmann::ordered_json> res{nori::cli::execute(request)};
    nori::resource::shutdown();
    return res;
}
} // namespace

namespace nori::cli
{
result<nlohmann::ordered_json> execute(const nlohmann::json& request)
{
    if (!request.is_object() || request.size() != 2)
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_request}};
    }
    if (!request.contains("method") || !request.at("method").is_string())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_request}};
    }
    if (!request.contains("params") || !request.at("params").is_object())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_request}};
    }
    return command::dispatch(
        request.at("method").get_ref<const std::string&>(),
        request.at("params")
    );
}

std::string serialize_response(result<nlohmann::ordered_json> value)
{
    nlohmann::ordered_json response(nlohmann::ordered_json::object());
    if (value)
    {
        response["result"] = std::move(*value);
    }
    else
    {
        nlohmann::ordered_json error{{"code", to_string(value.error().code)}};
        if (!value.error().diagnostics.empty())
        {
            error["data"]["diagnostics"] = std::move(value.error().diagnostics);
        }
        response["error"] = std::move(error);
    }
    return response.dump(-1, ' ', false, nlohmann::ordered_json::error_handler_t::replace);
}

int run()
{
#ifdef _WIN32
    ::SetConsoleOutputCP(CP_UTF8);
#endif

    auto res{execute_input()};
    const bool success{res.has_value()};
    std::println("{}", serialize_response(std::move(res)));
    return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
} // namespace nori::cli
