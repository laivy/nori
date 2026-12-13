#include <cstddef>
#include <vector>

#include <nori/asset/cook.hpp>

#include "file_io.hpp"
#include "image_decode.hpp"

namespace nori::asset
{
result<resource::image> cook_image(const std::filesystem::path& source_path, resource::image_format format, texture_compression_quality quality)
{
    const auto res{read_file(source_path)};
    if (!res)
    {
        return std::unexpected{res.error()};
    }
    return decode_image(*res, format, quality);
}
} // namespace nori::asset
