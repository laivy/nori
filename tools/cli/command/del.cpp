#include <optional>

#include <nlohmann/json.hpp>

#include <nori/resource.hpp>

#include "command.hpp"
#include "common.hpp"
#include "session.hpp"

namespace nori::cli::command
{
std::optional<del_args> parse_del_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"path"}))
    {
        return std::nullopt;
    }
    if (!params.at("path").is_string())
    {
        return std::nullopt;
    }
    return del_args{resource::path{params.at("path").get_ref<const std::string&>()}};
}

result<nlohmann::ordered_json> del(session& sess, const del_args& args)
{
    const auto target{sess.find(args.path)};
    if (!target)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(target.error())}};
    }

    const resource::handle root{resource::root_of(*target)};
    if (*target == root)
    {
        if (const auto res{sess.remove_document(args.path)}; !res)
        {
            return std::unexpected{res.error()};
        }
        return nlohmann::ordered_json(nullptr);
    }

    const auto editable{sess.edit(args.path)};
    if (!editable)
    {
        return std::unexpected{editable.error()};
    }
    const resource::handle edit_root{resource::root_of(*editable)};
    if (const resource::result<void> res{resource::remove(*editable)}; !res)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(res.error())}};
    }
    sess.mark_modified(edit_root);
    return nlohmann::ordered_json(nullptr);
}
} // namespace nori::cli::command
