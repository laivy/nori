#pragma once
#include <expected>
#include <string_view>

namespace nori::audio
{
enum class error_code
{
    invalid_argument,
    unsupported,
    device_unavailable,
    backend_initialization_failed,
    invalid_audio_data,
    resource_creation_failed,
    bus_depth_exceeded,
    playback_failed
};

template <typename T>
using result = std::expected<T, error_code>;

constexpr std::string_view to_string(error_code error)
{
    switch (error)
    {
    case error_code::invalid_argument:
    {
        return "invalid audio argument";
    }
    case error_code::unsupported:
    {
        return "audio format or operation is unsupported";
    }
    case error_code::device_unavailable:
    {
        return "audio output device is unavailable";
    }
    case error_code::backend_initialization_failed:
    {
        return "audio backend initialization failed";
    }
    case error_code::invalid_audio_data:
    {
        return "invalid audio data";
    }
    case error_code::resource_creation_failed:
    {
        return "audio resource creation failed";
    }
    case error_code::bus_depth_exceeded:
    {
        return "audio bus hierarchy depth exceeded";
    }
    case error_code::playback_failed:
    {
        return "audio playback failed";
    }
    default:
        return "unknown audio error";
    }
}
} // namespace nori::audio
