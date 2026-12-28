#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>

#include <nori/asset/error_code.hpp>
#include <nori/resource/audio.hpp>
#include <nori/resource/binary.hpp>
#include <nori/resource/image.hpp>
#include <nori/resource/model.hpp>

namespace nori::asset
{
enum class texture_compression_quality : std::uint8_t
{
    quick,
    normal
};

result<resource::audio> cook_audio(const std::filesystem::path& source_path, std::optional<resource::audio_format> format = std::nullopt);
result<resource::binary> cook_binary(const std::filesystem::path& source_path);
result<resource::image> cook_image(const std::filesystem::path& source_path, resource::image_format format, texture_compression_quality quality = texture_compression_quality::quick);
result<resource::model> cook_model(const std::filesystem::path& source_path, texture_compression_quality quality = texture_compression_quality::quick);
result<resource::binary> cook_shader(const std::filesystem::path& source_path);
} // namespace nori::asset
