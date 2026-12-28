#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "command.hpp"
#include "common.hpp"
#include "session.hpp"

namespace nori::cli::command
{
std::optional<reorder_args> parse_reorder_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"path", "position"}))
    {
        return std::nullopt;
    }
    if (!params.at("path").is_string())
    {
        return std::nullopt;
    }
    const result<std::size_t> position{parse_position(params.at("position"))};
    if (!position)
    {
        return std::nullopt;
    }
    return reorder_args{resource::path{params.at("path").get_ref<const std::string&>()}, *position};
}

result<nlohmann::ordered_json> reorder(session& sess, const reorder_args& args)
{
    if (args.path.has_file_path() && !args.path.has_subpath())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }
    const auto target{sess.find(args.path)};
    if (!target)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(target.error())}};
    }
    if (*target == resource::root_of(*target))
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }
    const resource::handle parent{resource::parent_of(*target)};
    const auto siblings{resource::children_of(parent)};
    if (!siblings)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(siblings.error())}};
    }
    const auto it{std::ranges::find(*siblings, *target)};
    if (it != siblings->end() && static_cast<std::size_t>(it - siblings->begin()) == args.position)
    {
        return nlohmann::ordered_json(nullptr);
    }
    const auto editable{sess.edit(args.path)};
    if (!editable)
    {
        return std::unexpected{editable.error()};
    }
    if (const auto res{resource::reorder(*editable, args.position)}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    sess.mark_modified(*editable);
    return nlohmann::ordered_json(nullptr);
}
} // namespace nori::cli::command
