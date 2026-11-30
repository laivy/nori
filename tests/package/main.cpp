#include <nori/asset.hpp>
#include <nori/math.hpp>

int main()
{
    if (nori::math::length(nori::math::vec2{3.0f, 4.0f}) != 5.0f)
    {
        return 1;
    }

    const auto compiled{nori::asset::cook_shader(NORI_TEST_SHADER_PATH)};
    if (compiled || compiled.error().code != nori::asset::error_code::unsupported_platform)
    {
        return 2;
    }

    const auto image{nori::asset::cook_image(NORI_TEST_SHADER_PATH, nori::resource::image_format::rgba8_unorm)};
    return image ? 3 : 0;
}
