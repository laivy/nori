#include <cstddef>
#include <ranges>
#include <utility>

#include "command.hpp"
#include "common.hpp"

namespace nori::cli::command
{
result<nlohmann::ordered_json> batch(session& sess, const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"operations"}) || !params.at("operations").is_array())
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    const nlohmann::json& operations{params.at("operations")};
    nlohmann::ordered_json values(nlohmann::ordered_json::array());
    for (const auto [index, operation] : operations | std::views::enumerate)
    {
        auto res{execute_operation(sess, operation)};
        if (!res)
        {
            res.error().data["operation_index"] = static_cast<std::size_t>(index);
            if (const auto fields{operation.find("params")}; fields != operation.end() && fields->is_object())
            {
                for (const char* key : {"path", "source", "destination", "before", "after"})
                {
                    if (const auto value{fields->find(key)}; value != fields->end() && value->is_string())
                    {
                        res.error().data[key] = *value;
                    }
                }
            }
            return std::unexpected{std::move(res.error())};
        }
        values.push_back(std::move(*res));
    }
    return values;
}
} // namespace nori::cli::command
