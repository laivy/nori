#pragma once
#include <memory>
#include <optional>
#include <type_traits>

#include <Windows.h>

#include <nori/math/integer_vector.hpp>
#include <nori/platform/error_code.hpp>
#include <nori/resource/image.hpp>

namespace nori::platform
{
class icon_deleter
{
public:
    void operator()(HICON icon) const;
};

using unique_icon = std::unique_ptr<std::remove_pointer_t<HICON>, icon_deleter>;

result<unique_icon> create_icon(resource::image_view image, std::optional<math::uvec2> hotspot);
} // namespace nori::platform
