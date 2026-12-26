#include <array>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>

#if defined(_WIN32)
#include <nori/core/win32.hpp>
#endif

namespace
{
TEST(encoding_test, path_conversion_round_trips_unicode_paths)
{
    constexpr std::array<std::string_view, 5> paths{
        "",
        "ascii/file.txt",
        "한글/파일.nori",
        "조합/e\u0301.txt",
        "보조 평면/😀.bin"
    };

    for (const std::string_view path : paths)
    {
        EXPECT_EQ(nori::core::path_to_utf8(nori::core::utf8_to_path(path)), path);
    }
}

#if defined(_WIN32)
TEST(encoding_test, utf16_conversion_round_trips_unicode_text)
{
    constexpr std::array<std::string_view, 6> texts{
        "",
        "Nori",
        "한글 창 제목",
        "e\u0301",
        "😀",
        std::string_view{"A\0B", 3}
    };

    for (const std::string_view text : texts)
    {
        const std::wstring utf16{nori::core::utf8_to_utf16(text)};
        EXPECT_EQ(nori::core::utf16_to_utf8(utf16), text);
    }
}

TEST(encoding_test, utf8_to_utf16_rejects_overlong_utf8)
{
    EXPECT_TRUE(nori::core::utf8_to_utf16(std::string_view{"\xC0\xAF", 2}).empty());
}

TEST(encoding_test, utf16_to_utf8_rejects_an_unpaired_surrogate)
{
    EXPECT_TRUE(nori::core::utf16_to_utf8(std::wstring_view{L"\xD800", 1}).empty());
}

#endif
} // namespace
