#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <stb_image.h>

#include <nori/math/vector.hpp>

#include "image_decode.hpp"

// SAL 매크로가 표준 헤더에 영향을 주지 않도록 마지막에 포함
#include <DirectXTex.h>

namespace
{
constexpr std::uint32_t maximum_dimension{16384};
constexpr std::array png_signature{
    std::byte{0x89}, std::byte{'P'}, std::byte{'N'}, std::byte{'G'},
    std::byte{0x0D}, std::byte{0x0A}, std::byte{0x1A}, std::byte{0x0A}
};
constexpr std::array jpeg_signature{
    std::byte{0xFF}, std::byte{0xD8}
};

std::string hresult_diagnostics(const char* operation, HRESULT result)
{
    return std::format("{} failed with HRESULT {}", operation, result);
}

nori::asset::result<nori::resource::image> load_image(std::span<const std::byte> data)
{
    if (data.empty())
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::invalid_format,
            .diagnostics = "image is empty"
        }};
    }

    if (!std::ranges::starts_with(data, png_signature) && !std::ranges::starts_with(data, jpeg_signature))
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::unsupported_format,
            .diagnostics = "only PNG and JPEG images are supported"
        }};
    }

    if (!std::in_range<int>(data.size()))
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::unsupported_format,
            .diagnostics = "image exceeds maximum supported byte size"
        }};
    }

    const stbi_uc* const source{reinterpret_cast<const stbi_uc*>(data.data())};
    const int size{static_cast<int>(data.size())};
    int width{};
    int height{};
    int channels{};
    if (!stbi_info_from_memory(source, size, &width, &height, &channels))
    {
        const char* const reason{stbi_failure_reason()};
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::invalid_format,
            .diagnostics = reason ? reason : "failed to inspect image"
        }};
    }
    if (width <= 0 || height <= 0 || static_cast<std::uint32_t>(width) > maximum_dimension || static_cast<std::uint32_t>(height) > maximum_dimension || stbi_is_16_bit_from_memory(source, size))
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::unsupported_format,
            .diagnostics = "only PNG and JPEG images up to 16384 by 16384 with up to 8 bits per channel are supported"
        }};
    }

    stbi_uc* const pixels{stbi_load_from_memory(source, size, &width, &height, &channels, 4)};
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> decoded{pixels, &stbi_image_free};
    if (!decoded)
    {
        const char* const reason{stbi_failure_reason()};
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::invalid_format,
            .diagnostics = reason ? reason : "failed to decode image"
        }};
    }

    const std::size_t pixel_bytes{static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4};
    const std::span<const std::byte> bytes{std::as_bytes(std::span{decoded.get(), pixel_bytes})};
    return nori::resource::image{
        .format = nori::resource::image_format::rgba8_unorm,
        .width = static_cast<std::uint32_t>(width),
        .height = static_cast<std::uint32_t>(height),
        .mip_levels = 1,
        .data = {bytes.begin(), bytes.end()}
    };
}

void write_normal_mip(const DirectX::Image& source, DirectX::Image& destination)
{
    for (std::size_t y{0}; y < destination.height; ++y)
    {
        std::uint8_t* const output{destination.pixels + y * destination.rowPitch};
        for (std::size_t x{0}; x < destination.width; ++x)
        {
            nori::math::vec3 normal{};
            float alpha{};
            std::size_t sample_count{};
            for (std::size_t offset_y{0}; offset_y < 2; ++offset_y)
            {
                const std::size_t source_y{std::min(source.height - 1, y * 2 + offset_y)};
                const std::uint8_t* const input{source.pixels + source_y * source.rowPitch};
                for (std::size_t offset_x{0}; offset_x < 2; ++offset_x)
                {
                    const std::size_t source_x{std::min(source.width - 1, x * 2 + offset_x)};
                    const std::uint8_t* const pixel{input + source_x * 4};
                    normal += nori::math::vec3{
                        static_cast<float>(pixel[0]) / 127.5f - 1.0f,
                        static_cast<float>(pixel[1]) / 127.5f - 1.0f,
                        static_cast<float>(pixel[2]) / 127.5f - 1.0f,
                    };
                    alpha += pixel[3];
                    ++sample_count;
                }
            }
            normal = nori::math::normalize(normal);
            const auto encode = [](float value)
            {
                return static_cast<std::uint8_t>(std::clamp(value * 127.5f + 127.5f, 0.0f, 255.0f));
            };
            output[x * 4 + 0] = encode(normal.x);
            output[x * 4 + 1] = encode(normal.y);
            output[x * 4 + 2] = encode(normal.z);
            output[x * 4 + 3] = static_cast<std::uint8_t>(alpha / sample_count);
        }
    }
}

nori::asset::result<DirectX::ScratchImage> generate_mips(const DirectX::Image& source, nori::resource::image_format format)
{
    DirectX::ScratchImage result;
    if (source.width == 1 && source.height == 1)
    {
        if (const HRESULT initialized{result.InitializeFromImage(source)}; FAILED(initialized))
        {
            return std::unexpected{nori::asset::error{
                .code = nori::asset::error_code::invalid_format,
                .diagnostics = hresult_diagnostics("DirectXTex mip initialization", initialized)
            }};
        }
        return result;
    }
    if (format == nori::resource::image_format::bc5_unorm)
    {
        const std::size_t mip_count{static_cast<std::size_t>(std::bit_width(std::max(source.width, source.height)))};
        if (const HRESULT initialized{result.Initialize2D(
                DXGI_FORMAT_R8G8B8A8_UNORM, source.width, source.height, 1, mip_count
            )};
            FAILED(initialized))
        {
            return std::unexpected{nori::asset::error{
                .code = nori::asset::error_code::invalid_format,
                .diagnostics = hresult_diagnostics("DirectXTex mip initialization", initialized)
            }};
        }
        DirectX::Image* const base{const_cast<DirectX::Image*>(result.GetImage(0, 0, 0))};
        for (std::size_t y{0}; y < source.height; ++y)
        {
            std::copy_n(
                source.pixels + y * source.rowPitch,
                source.width * 4,
                base->pixels + y * base->rowPitch
            );
        }
        for (std::size_t mip{1}; mip < mip_count; ++mip)
        {
            DirectX::Image* const destination{const_cast<DirectX::Image*>(result.GetImage(mip, 0, 0))};
            write_normal_mip(*result.GetImage(mip - 1, 0, 0), *destination);
        }
        return result;
    }

    DirectX::TEX_FILTER_FLAGS flags{DirectX::TEX_FILTER_FORCE_NON_WIC};
    if (format == nori::resource::image_format::bc7_unorm_srgb)
    {
        flags = static_cast<DirectX::TEX_FILTER_FLAGS>(
            flags | DirectX::TEX_FILTER_SRGB_IN | DirectX::TEX_FILTER_SRGB_OUT
        );
    }
    if (const HRESULT hr{DirectX::GenerateMipMaps(source, flags, 0, result)}; FAILED(hr))
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::invalid_format,
            .diagnostics = hresult_diagnostics("DirectXTex mip generation", hr)
        }};
    }
    return result;
}

DXGI_FORMAT to_dxgi_format(nori::resource::image_format format)
{
    switch (format)
    {
    case nori::resource::image_format::bc5_unorm:
    {
        return DXGI_FORMAT_BC5_UNORM;
    }
    case nori::resource::image_format::bc7_unorm:
    {
        return DXGI_FORMAT_BC7_UNORM;
    }
    case nori::resource::image_format::bc7_unorm_srgb:
    {
        return DXGI_FORMAT_BC7_UNORM_SRGB;
    }
    default:
        return DXGI_FORMAT_UNKNOWN;
    }
}

nori::asset::result<DirectX::ScratchImage> compress_image(const DirectX::ScratchImage& source, nori::resource::image_format format, nori::asset::texture_compression_quality quality)
{
    DirectX::ScratchImage result;
    DirectX::TEX_COMPRESS_FLAGS flags{DirectX::TEX_COMPRESS_DEFAULT};
    if ((format == nori::resource::image_format::bc7_unorm ||
            format == nori::resource::image_format::bc7_unorm_srgb) &&
        quality == nori::asset::texture_compression_quality::quick)
    {
        flags = static_cast<DirectX::TEX_COMPRESS_FLAGS>(
            flags | DirectX::TEX_COMPRESS_BC7_QUICK
        );
    }
    if (const HRESULT hr{DirectX::Compress(
            source.GetImages(),
            source.GetImageCount(),
            source.GetMetadata(),
            to_dxgi_format(format),
            flags,
            DirectX::TEX_THRESHOLD_DEFAULT,
            result
        )};
        FAILED(hr))
    {
        return std::unexpected{nori::asset::error{
            .code = nori::asset::error_code::invalid_format,
            .diagnostics = hresult_diagnostics("DirectXTex BC compression", hr)
        }};
    }
    return result;
}

nori::resource::image copy_image(const DirectX::ScratchImage& source, nori::resource::image_format format)
{
    const DirectX::TexMetadata metadata{source.GetMetadata()};
    nori::resource::image result{
        .format = format,
        .width = static_cast<std::uint32_t>(metadata.width),
        .height = static_cast<std::uint32_t>(metadata.height),
        .mip_levels = static_cast<std::uint32_t>(metadata.mipLevels)
    };
    for (std::size_t mip{0}; mip < metadata.mipLevels; ++mip)
    {
        const DirectX::Image* const image{source.GetImage(mip, 0, 0)};
        const std::size_t row_count{std::max<std::size_t>(1, (image->height + 3) / 4)};
        const std::size_t row_size{std::max<std::size_t>(1, (image->width + 3) / 4) * 16};
        result.data.reserve(result.data.size() + row_count * row_size);
        for (std::size_t row{0}; row < row_count; ++row)
        {
            result.data.append_range(
                std::as_bytes(std::span{image->pixels + row * image->rowPitch, row_size})
            );
        }
    }
    return result;
}

nori::asset::result<nori::resource::image> compress_rgba(const nori::resource::image& rgba, nori::resource::image_format format, nori::asset::texture_compression_quality quality)
{
    const DirectX::Image pixels{
        .width = rgba.width,
        .height = rgba.height,
        .format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .rowPitch = static_cast<std::size_t>(rgba.width) * 4,
        .slicePitch = rgba.data.size(),
        .pixels = const_cast<unsigned char*>(reinterpret_cast<const unsigned char*>(rgba.data.data()))
    };
    auto mips{generate_mips(pixels, format)};
    if (!mips)
    {
        return std::unexpected{std::move(mips).error()};
    }

    auto compressed{compress_image(*mips, format, quality)};
    if (!compressed)
    {
        return std::unexpected{std::move(compressed).error()};
    }

    return copy_image(*compressed, format);
}
} // namespace

namespace nori::asset
{
result<resource::image> compress_orm(const resource::image& rgba, texture_compression_quality quality)
{
    return compress_rgba(rgba, resource::image_format::bc7_unorm, quality);
}

result<resource::image> decode_image(std::span<const std::byte> data, resource::image_format format, texture_compression_quality quality)
{
    if (format != resource::image_format::rgba8_unorm &&
        format != resource::image_format::bc5_unorm &&
        format != resource::image_format::bc7_unorm &&
        format != resource::image_format::bc7_unorm_srgb)
    {
        return std::unexpected{error{.code = error_code::unsupported_format}};
    }

    auto rgba{load_image(data)};
    if (!rgba)
    {
        return std::unexpected{std::move(rgba).error()};
    }

    if (format == resource::image_format::rgba8_unorm)
    {
        return std::move(*rgba);
    }

    return compress_rgba(*rgba, format, quality);
}
} // namespace nori::asset
