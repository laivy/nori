#include <array>
#include <charconv>
#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "property.hpp"

namespace
{
std::string_view to_string(nori::resource::property_type type)
{
    switch (type)
    {
    case nori::resource::property_type::empty:
    {
        return "empty";
    }
    case nori::resource::property_type::boolean:
    {
        return "bool";
    }
    case nori::resource::property_type::int32:
    {
        return "int32";
    }
    case nori::resource::property_type::int64:
    {
        return "int64";
    }
    case nori::resource::property_type::float32:
    {
        return "float";
    }
    case nori::resource::property_type::string:
    {
        return "string";
    }
    case nori::resource::property_type::image:
    {
        return "image";
    }
    case nori::resource::property_type::binary:
    {
        return "binary";
    }
    case nori::resource::property_type::audio:
    {
        return "audio";
    }
    default:
        std::unreachable();
    }
}

std::string_view to_string(nori::resource::audio_format format)
{
    switch (format)
    {
    case nori::resource::audio_format::pcm_s16:
    {
        return "pcm-s16";
    }
    case nori::resource::audio_format::pcm_f32:
    {
        return "pcm-f32";
    }
    case nori::resource::audio_format::mp3:
    {
        return "mp3";
    }
    case nori::resource::audio_format::flac:
    {
        return "flac";
    }
    default:
        return "unknown";
    }
}

std::string_view to_string(nori::resource::image_format format)
{
    switch (format)
    {
    case nori::resource::image_format::rgba8_unorm:
    {
        return "rgba8";
    }
    case nori::resource::image_format::bc5_unorm:
    {
        return "bc5";
    }
    case nori::resource::image_format::bc7_unorm:
    {
        return "bc7";
    }
    case nori::resource::image_format::bc7_unorm_srgb:
    {
        return "bc7-srgb";
    }
    default:
        return "unknown";
    }
}

double to_json_number(float value)
{
    std::array<char, 64> buffer{};
    const auto [end, error]{std::to_chars(buffer.data(), buffer.data() + buffer.size(), value)};
    if (error != std::errc{})
    {
        return static_cast<double>(value);
    }

    double result{};
    const auto [parsed_end, parse_error]{std::from_chars(buffer.data(), end, result)};
    if (parse_error != std::errc{} || parsed_end != end)
    {
        return static_cast<double>(value);
    }
    return result;
}

template <nori::resource::gettable T>
nori::cli::result<nlohmann::ordered_json> value_to_json(nori::resource::handle handle, nori::resource::property_type type)
{
    auto res{nori::cli::command::read_property<T>(handle)};
    if (!res)
    {
        return std::unexpected{res.error()};
    }
    if constexpr (std::same_as<T, float>)
    {
        return nlohmann::ordered_json{{"type", to_string(type)}, {"value", to_json_number(*res)}};
    }
    else
    {
        return nlohmann::ordered_json{{"type", to_string(type)}, {"value", std::move(*res)}};
    }
}
} // namespace

namespace nori::cli::command
{
result<nlohmann::ordered_json> to_json(resource::handle handle)
{
    if (handle == resource::root_of(handle))
    {
        return nlohmann::ordered_json::object();
    }

    const resource::property_type type{resource::type_of(handle)};
    switch (type)
    {
    case resource::property_type::empty:
    {
        return nlohmann::ordered_json{{"type", to_string(type)}};
    }
    case resource::property_type::boolean:
    {
        return value_to_json<bool>(handle, type);
    }
    case resource::property_type::int32:
    {
        return value_to_json<std::int32_t>(handle, type);
    }
    case resource::property_type::int64:
    {
        return value_to_json<std::int64_t>(handle, type);
    }
    case resource::property_type::float32:
    {
        return value_to_json<float>(handle, type);
    }
    case resource::property_type::string:
    {
        return value_to_json<std::string>(handle, type);
    }
    case resource::property_type::image:
    {
        const auto image{read_property<resource::image_view>(handle)};
        if (!image)
        {
            return std::unexpected{image.error()};
        }
        return nlohmann::ordered_json{
            {"type", to_string(type)},
            {"format", to_string(image->format)},
            {"width", image->width},
            {"height", image->height},
            {"mip_levels", image->mip_levels}
        };
    }
    case resource::property_type::binary:
    {
        const auto binary{read_property<resource::binary_view>(handle)};
        if (!binary)
        {
            return std::unexpected{binary.error()};
        }
        return nlohmann::ordered_json{{"type", to_string(type)}, {"size", binary->data.size()}};
    }
    case resource::property_type::audio:
    {
        const auto audio{read_property<resource::audio_view>(handle)};
        if (!audio)
        {
            return std::unexpected{audio.error()};
        }
        return nlohmann::ordered_json{
            {"type", to_string(type)},
            {"format", to_string(audio->format)},
            {"sample_rate", audio->sample_rate},
            {"channels", audio->channels},
            {"frame_count", audio->frame_count},
            {"size", audio->data.size()}
        };
    }
    default:
        std::unreachable();
    }
}
} // namespace nori::cli::command
