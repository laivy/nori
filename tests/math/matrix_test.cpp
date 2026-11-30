#include <gtest/gtest.h>

#include <nori/math/matrix.hpp>

namespace
{
TEST(matrix_test, row_major)
{
    constexpr nori::math::mat4 translation{
        1.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        1.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        1.0f,
        0.0f,
        10.0f,
        20.0f,
        30.0f,
        1.0f,
    };
    constexpr nori::math::mat4 scale{
        2.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        3.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        4.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        1.0f,
    };
    constexpr nori::math::vec4 point{1.0f, 2.0f, 3.0f, 1.0f};

    static_assert(point * nori::math::mat4::identity == point);
    static_assert(point * translation == nori::math::vec4{11.0f, 22.0f, 33.0f, 1.0f});
    static_assert(point * translation * scale == nori::math::vec4{22.0f, 66.0f, 132.0f, 1.0f});
    static_assert(translation * nori::math::mat4::identity == translation);
    static_assert(point * (translation * scale) == point * translation * scale);
    static_assert(nori::math::transpose(nori::math::transpose(translation)) == translation);
}
}
