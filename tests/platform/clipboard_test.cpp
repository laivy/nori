#include <string_view>

#include <Windows.h>

#include <gtest/gtest.h>

#include <nori/platform.hpp>

namespace
{
void check_clipboard()
{
    if (CountClipboardFormats() != 0)
    {
        GTEST_SKIP() << "Non-interactive clipboard already in use";
    }
    ASSERT_EQ(nori::platform::clipboard_text(), "");
    constexpr std::string_view text{"Nori 한글 \U0001F600\r\nLine 2"};
    ASSERT_TRUE(nori::platform::set_clipboard_text(text));
    EXPECT_EQ(nori::platform::clipboard_text(), text);

    const std::unexpected invalid{nori::platform::error_code::invalid_clipboard_text};
    EXPECT_EQ(nori::platform::set_clipboard_text("\xff"), invalid);
    EXPECT_EQ(nori::platform::set_clipboard_text(std::string_view{"a\0b", 3}), invalid);
    EXPECT_EQ(nori::platform::clipboard_text(), text);

    ASSERT_TRUE(nori::platform::set_clipboard_text(""));
    EXPECT_TRUE(IsClipboardFormatAvailable(CF_UNICODETEXT));
    EXPECT_EQ(nori::platform::clipboard_text(), "");
    ASSERT_TRUE(OpenClipboard(nullptr));
    EXPECT_TRUE(EmptyClipboard());
    EXPECT_TRUE(CloseClipboard());
}

TEST(clipboard_test, exchanges_utf8_text_without_a_game_window)
{
    const HWINSTA original{GetProcessWindowStation()};
    const HDESK desktop{GetThreadDesktop(GetCurrentThreadId())};
    const HWINSTA station{CreateWindowStationW(nullptr, 0, GENERIC_ALL, nullptr)};
    if (!station)
    {
        GTEST_SKIP() << "Cannot create an isolated window station: " << GetLastError();
    }
    USEROBJECTFLAGS flags{};
    ASSERT_TRUE(GetUserObjectInformationW(station, UOI_FLAGS, &flags, sizeof(flags), nullptr));
    ASSERT_EQ(flags.dwFlags & WSF_VISIBLE, 0u);
    ASSERT_TRUE(SetProcessWindowStation(station));
    const HDESK isolated{CreateDesktopW(L"Nori", nullptr, nullptr, 0, GENERIC_ALL, nullptr)};
    if (isolated && SetThreadDesktop(isolated))
    {
        check_clipboard();
        EXPECT_TRUE(SetThreadDesktop(desktop));
    }
    else
    {
        ADD_FAILURE() << "Cannot access isolated desktop: " << GetLastError();
    }
    if (isolated)
    {
        EXPECT_TRUE(CloseDesktop(isolated));
    }
    EXPECT_TRUE(SetProcessWindowStation(original));
    EXPECT_TRUE(CloseWindowStation(station));
}
} // namespace
