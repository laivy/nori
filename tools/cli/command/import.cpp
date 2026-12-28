#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <nlohmann/json.hpp>

#include <nori/asset.hpp>
#include <nori/core/encoding.hpp>
#include <nori/resource.hpp>

#include "command.hpp"
#include "common.hpp"
#include "session.hpp"

namespace
{
nori::cli::error_code to_error_code(nori::asset::error_code code)
{
    switch (code)
    {
    case nori::asset::error_code::io_failure:
    {
        return nori::cli::error_code::io_error;
    }
    case nori::asset::error_code::invalid_format:
    {
        return nori::cli::error_code::invalid_format;
    }
    case nori::asset::error_code::unsupported_format:
    {
        return nori::cli::error_code::unsupported_format;
    }
    case nori::asset::error_code::unsupported_platform:
    {
        return nori::cli::error_code::unsupported_platform;
    }
    default:
        std::unreachable();
    }
}

nori::cli::error to_cli_error(nori::asset::error error)
{
    nori::cli::error result{.code = to_error_code(error.code)};
    if (!error.diagnostics.empty())
    {
        result.data = {{"diagnostics", std::move(error.diagnostics)}};
    }
    return result;
}

std::optional<nori::cli::command::import_type> parse_import_type(std::string_view value)
{
    if (value == "audio")
    {
        return nori::cli::command::import_type::audio;
    }
    if (value == "binary")
    {
        return nori::cli::command::import_type::binary;
    }
    if (value == "image")
    {
        return nori::cli::command::import_type::image;
    }
    if (value == "model")
    {
        return nori::cli::command::import_type::model;
    }
    if (value == "shader")
    {
        return nori::cli::command::import_type::shader;
    }
    return std::nullopt;
}

std::optional<nori::resource::audio_format> parse_audio_format(std::string_view value)
{
    if (value == "pcm-s16")
    {
        return nori::resource::audio_format::pcm_s16;
    }
    if (value == "pcm-f32")
    {
        return nori::resource::audio_format::pcm_f32;
    }
    if (value == "mp3")
    {
        return nori::resource::audio_format::mp3;
    }
    if (value == "flac")
    {
        return nori::resource::audio_format::flac;
    }
    return std::nullopt;
}

std::optional<nori::resource::image_format> parse_image_format(std::string_view value)
{
    if (value == "rgba8")
    {
        return nori::resource::image_format::rgba8_unorm;
    }
    if (value == "bc5")
    {
        return nori::resource::image_format::bc5_unorm;
    }
    if (value == "bc7")
    {
        return nori::resource::image_format::bc7_unorm;
    }
    if (value == "bc7-srgb")
    {
        return nori::resource::image_format::bc7_unorm_srgb;
    }
    return std::nullopt;
}

std::optional<nori::asset::texture_compression_quality> parse_quality(std::string_view value)
{
    if (value == "quick")
    {
        return nori::asset::texture_compression_quality::quick;
    }
    if (value == "normal")
    {
        return nori::asset::texture_compression_quality::normal;
    }
    return std::nullopt;
}

nori::cli::result<std::variant<nori::resource::audio, nori::resource::image, nori::resource::binary, nori::resource::model>> cook(nori::cli::command::import_type type, const std::filesystem::path& source, nori::resource::image_format image_format, std::optional<nori::resource::audio_format> audio_format, nori::asset::texture_compression_quality quality)
{
    switch (type)
    {
    case nori::cli::command::import_type::audio:
    {
        auto value{nori::asset::cook_audio(source, audio_format)};
        if (!value)
        {
            return std::unexpected{to_cli_error(std::move(value).error())};
        }
        return std::move(*value);
    }
    case nori::cli::command::import_type::binary:
    {
        auto value{nori::asset::cook_binary(source)};
        if (!value)
        {
            return std::unexpected{to_cli_error(std::move(value).error())};
        }
        return std::move(*value);
    }
    case nori::cli::command::import_type::image:
    {
        auto value{nori::asset::cook_image(source, image_format, quality)};
        if (!value)
        {
            return std::unexpected{to_cli_error(std::move(value).error())};
        }
        return std::move(*value);
    }
    case nori::cli::command::import_type::model:
    {
        auto value{nori::asset::cook_model(source, quality)};
        if (!value)
        {
            return std::unexpected{to_cli_error(std::move(value).error())};
        }
        return std::move(*value);
    }
    case nori::cli::command::import_type::shader:
    {
        auto value{nori::asset::cook_shader(source)};
        if (!value)
        {
            return std::unexpected{to_cli_error(std::move(value).error())};
        }
        return std::move(*value);
    }
    default:
        std::unreachable();
    }
}
} // namespace

namespace nori::cli::command
{
std::optional<import_args> parse_import_args(const nlohmann::json& params)
{
    if (!has_valid_param_keys(params, {"type", "path", "source"}, {"format", "quality"}))
    {
        return std::nullopt;
    }
    if (!params.at("type").is_string() || !params.at("path").is_string())
    {
        return std::nullopt;
    }
    const std::optional<import_type> type{parse_import_type(params.at("type").get_ref<const std::string&>())};
    if (!type)
    {
        return std::nullopt;
    }

    resource::image_format image_format{resource::image_format::rgba8_unorm};
    std::optional<resource::audio_format> audio_format;
    if (const auto option{params.find("format")}; option != params.end())
    {
        if (!option->is_string())
        {
            return std::nullopt;
        }
        if (*type == import_type::image)
        {
            const std::optional<resource::image_format> parsed{parse_image_format(option->get_ref<const std::string&>())};
            if (!parsed)
            {
                return std::nullopt;
            }
            image_format = *parsed;
        }
        else if (*type == import_type::audio)
        {
            const std::optional<resource::audio_format> parsed{parse_audio_format(option->get_ref<const std::string&>())};
            if (!parsed)
            {
                return std::nullopt;
            }
            audio_format = *parsed;
        }
        else
        {
            return std::nullopt;
        }
    }

    asset::texture_compression_quality quality{asset::texture_compression_quality::quick};
    if (const auto option{params.find("quality")}; option != params.end())
    {
        if ((*type != import_type::image && *type != import_type::model) || !option->is_string())
        {
            return std::nullopt;
        }
        const std::optional<asset::texture_compression_quality> parsed{parse_quality(option->get_ref<const std::string&>())};
        if (!parsed)
        {
            return std::nullopt;
        }
        quality = *parsed;
    }

    std::filesystem::path source;
    const nlohmann::json& raw_source{params.at("source")};
    if (*type == import_type::model)
    {
        if (!raw_source.is_object() || !has_valid_param_keys(raw_source, {"model"}, {}) || !raw_source.at("model").is_string() || raw_source.at("model").get_ref<const std::string&>().empty() || raw_source.at("model").get_ref<const std::string&>().contains('\0'))
        {
            return std::nullopt;
        }
        source = core::utf8_to_path(raw_source.at("model").get_ref<const std::string&>());
    }
    else
    {
        if (!raw_source.is_string() || raw_source.get_ref<const std::string&>().empty())
        {
            return std::nullopt;
        }
        source = core::utf8_to_path(raw_source.get_ref<const std::string&>());
    }
    return import_args{
        *type,
        std::move(source),
        resource::path{params.at("path").get_ref<const std::string&>()},
        image_format,
        audio_format,
        quality
    };
}

result<nlohmann::ordered_json> import(session& sess, const import_args& args)
{
    auto cooked{cook(args.type, args.source, args.image_format, args.audio_format, args.quality)};
    if (!cooked)
    {
        return std::unexpected{std::move(cooked).error()};
    }

    if (is_root_path(args.destination))
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }
    const auto target{sess.ensure(args.destination)};
    if (!target)
    {
        return std::unexpected{target.error()};
    }
    if (*target == resource::root_of(*target))
    {
        return std::unexpected{nori::cli::error{.code = error_code::invalid_argument}};
    }

    const auto stored{std::visit([&](auto&& value)
    {
        return resource::set(*target, std::move(value));
    }, std::move(*cooked))};
    if (!stored)
    {
        return std::unexpected{nori::cli::error{.code = to_error_code(stored.error())}};
    }
    sess.mark_modified(*target);
    return nlohmann::ordered_json(nullptr);
}
} // namespace nori::cli::command
