#include <algorithm>
#include <array>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "command.hpp"
#include "session.hpp"

namespace
{
struct entry
{
    std::string_view name;
    nori::cli::result<nlohmann::ordered_json> (*execute)(nori::cli::command::session&, const nlohmann::json&);
};

template <auto Parse, auto Execute>
nori::cli::result<nlohmann::ordered_json> run(nori::cli::command::session& sess, const nlohmann::json& params)
{
    const auto args{Parse(params)};
    if (!args)
    {
        return std::unexpected{nori::cli::error{.code = nori::cli::error_code::invalid_argument}};
    }
    return Execute(sess, *args);
}

constexpr auto entries{std::to_array<entry>({
    // 조회
    {"diff", run<&nori::cli::command::parse_diff_args, &nori::cli::command::diff>},
    {"exists", run<&nori::cli::command::parse_exists_args, &nori::cli::command::exists>},
    {"get", run<&nori::cli::command::parse_get_args, &nori::cli::command::get>},
    {"tree", run<&nori::cli::command::parse_tree_args, &nori::cli::command::tree>},

    // 수정
    {"import", run<&nori::cli::command::parse_import_args, &nori::cli::command::import>},
    {"set", run<&nori::cli::command::parse_set_args, &nori::cli::command::set>},

    // 구조
    {"copy", run<&nori::cli::command::parse_copy_args, &nori::cli::command::copy>},
    {"move", run<&nori::cli::command::parse_move_args, &nori::cli::command::move>},
    {"rename", run<&nori::cli::command::parse_rename_args, &nori::cli::command::rename>},
    {"reorder", run<&nori::cli::command::parse_reorder_args, &nori::cli::command::reorder>},

    // 삭제
    {"del", run<&nori::cli::command::parse_del_args, &nori::cli::command::del>},
})};

struct request_args
{
    std::string_view method;
    const nlohmann::json& params;
};

std::optional<request_args> parse_request(const nlohmann::json& request)
{
    if (!request.is_object() || request.size() != 2)
    {
        return std::nullopt;
    }
    const auto method{request.find("method")};
    const auto params{request.find("params")};
    if (method == request.end() || !method->is_string() || params == request.end() || !params->is_object())
    {
        return std::nullopt;
    }
    return request_args{method->get_ref<const std::string&>(), *params};
}

nori::cli::result<nlohmann::ordered_json> dispatch(nori::cli::command::session& sess, const request_args& args)
{
    const auto it{std::ranges::find(entries, args.method, &entry::name)};
    if (it == entries.end())
    {
        return std::unexpected{nori::cli::error{.code = nori::cli::error_code::unknown_method}};
    }
    return it->execute(sess, args.params);
}
} // namespace

namespace nori::cli
{
result<nlohmann::ordered_json> execute(const nlohmann::json& request)
{
    const std::optional<request_args> args{parse_request(request)};
    if (!args)
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_request}};
    }
    command::session sess;
    result<nlohmann::ordered_json> response{args->method == "batch" ? command::batch(sess, args->params) : dispatch(sess, *args)};
    if (!response)
    {
        return response;
    }
    if (result<void> res{sess.commit()}; !res)
    {
        return std::unexpected{std::move(res.error())};
    }
    return response;
}
} // namespace nori::cli

namespace nori::cli::command
{
result<nlohmann::ordered_json> execute_operation(session& sess, const nlohmann::json& operation)
{
    const std::optional<request_args> args{parse_request(operation)};
    if (!args)
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_request}};
    }
    if (args->method == "batch")
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }
    return dispatch(sess, *args);
}
} // namespace nori::cli::command
