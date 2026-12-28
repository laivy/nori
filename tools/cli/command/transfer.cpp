#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "command.hpp"
#include "common.hpp"
#include "session.hpp"

namespace nori::cli::command
{
std::optional<copy_args> parse_copy_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"source", "destination"}))
    {
        return std::nullopt;
    }
    if (!params.at("source").is_string() || !params.at("destination").is_string())
    {
        return std::nullopt;
    }
    return copy_args{
        resource::path{params.at("source").get_ref<const std::string&>()},
        resource::path{params.at("destination").get_ref<const std::string&>()}
    };
}

result<nlohmann::ordered_json> copy(session& sess, const copy_args& args)
{
    if (args.source.has_file_path() && !args.source.has_subpath())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    const auto source{sess.find(args.source)};
    if (!source)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(source.error())}};
    }
    if (*source == resource::root_of(*source))
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    const auto destination{sess.ensure(args.destination)};
    if (!destination)
    {
        return std::unexpected{destination.error()};
    }

    // 같은 문서라면 목적지를 준비하면서 생성한 편집본에서 원본을 다시 조회
    const auto current_source{sess.find(args.source)};
    if (!current_source)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(current_source.error())}};
    }
    if (resource::parent_of(*current_source) == *destination)
    {
        return nlohmann::ordered_json(nullptr);
    }
    if (const auto res{resource::copy(*current_source, *destination)}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    sess.mark_modified(*destination);
    return nlohmann::ordered_json(nullptr);
}

std::optional<move_args> parse_move_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"source", "destination"}))
    {
        return std::nullopt;
    }
    if (!params.at("source").is_string() || !params.at("destination").is_string())
    {
        return std::nullopt;
    }
    return move_args{
        resource::path{params.at("source").get_ref<const std::string&>()},
        resource::path{params.at("destination").get_ref<const std::string&>()}
    };
}

result<nlohmann::ordered_json> move(session& sess, const move_args& args)
{
    if (args.source.has_file_path() && !args.source.has_subpath())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    const auto source{sess.edit(args.source)};
    if (!source)
    {
        return std::unexpected{source.error()};
    }
    if (*source == resource::root_of(*source))
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }
    const auto destination{sess.ensure(args.destination)};
    if (!destination)
    {
        return std::unexpected{destination.error()};
    }
    if (resource::parent_of(*source) == *destination)
    {
        return nlohmann::ordered_json(nullptr);
    }

    const resource::handle source_root{resource::root_of(*source)};
    const resource::handle destination_root{resource::root_of(*destination)};
    if (const auto res{resource::move(*source, *destination)}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }

    sess.mark_modified(source_root);
    if (source_root != destination_root)
    {
        sess.mark_modified(destination_root);
    }
    return nlohmann::ordered_json(nullptr);
}
} // namespace nori::cli::command
