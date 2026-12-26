#include <utility>

#include <nori/asset/cook.hpp>

#include "file_io.hpp"

namespace nori::asset
{
result<resource::binary> cook_binary(const std::filesystem::path& source_path)
{
    auto res{read_file(source_path)};
    if (!res)
    {
        return std::unexpected{std::move(res).error()};
    }
    return resource::binary{.data = std::move(*res)};
}
} // namespace nori::asset
