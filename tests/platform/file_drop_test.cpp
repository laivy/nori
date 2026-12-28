#include <cstring>
#include <string>

#include <ShlObj.h>

#include <gtest/gtest.h>

#include <nori/platform.hpp>
#include <nori/platform/win32.hpp>

namespace
{
void send_drop(nori::platform::window_handle window, const std::vector<std::filesystem::path>& paths, bool client = true)
{
    std::wstring names;
    for (const auto& path : paths)
    {
        names += path.native();
        names += L'\0';
    }
    const std::size_t bytes{(names.size() + 1) * sizeof(wchar_t)};
    const HGLOBAL memory{GlobalAlloc(GMEM_MOVEABLE, sizeof(DROPFILES) + bytes)};
    ASSERT_NE(memory, nullptr);
    DROPFILES* const drop{static_cast<DROPFILES*>(GlobalLock(memory))};
    ASSERT_NE(drop, nullptr);
    *drop = DROPFILES{.pFiles = sizeof(DROPFILES), .pt = {35, 61}, .fNC = !client, .fWide = TRUE};
    std::memcpy(drop + 1, names.c_str(), bytes);
    GlobalUnlock(memory);
    SendMessageW(nori::platform::native_window_handle(window), WM_DROPFILES, reinterpret_cast<WPARAM>(memory), 0);
}

TEST(file_drop_test, delivers_one_ordered_batch_to_the_enabled_window)
{
    const nori::platform::unique_window_handle first{nori::platform::create_window({.title = "First", .size = {400, 300}})};
    const nori::platform::unique_window_handle second{nori::platform::create_window({.title = "Second", .size = {400, 300}})};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    const nori::platform::window_handle id{first.get()};
    const std::vector<std::filesystem::path> paths{
        L"C:\\자료\\테스트 파일.png",
        L"C:\\자료\\폴더",
        L"C:\\" + std::wstring(150, L'a') + L"\\" + std::wstring(150, L'b') + L".png",
    };
    send_drop(id, paths);
    nori::platform::set_file_drop_enabled(id, true);
    send_drop(second.get(), paths);
    send_drop(id, paths, false);
    send_drop(id, paths);
    nori::platform::set_file_drop_enabled(id, false);
    send_drop(id, paths);

    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 1u);
    const nori::platform::file_drop_event* const drop{std::get_if<nori::platform::file_drop_event>(&events.front())};
    ASSERT_NE(drop, nullptr);
    EXPECT_EQ(drop->window, id);
    EXPECT_EQ(drop->position, (nori::math::vec2{35.0f, 61.0f}));
    EXPECT_EQ(drop->paths, paths);
}

TEST(file_drop_test, discards_pending_drops_when_the_target_is_destroyed)
{
    nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    nori::platform::set_file_drop_enabled(owner.get(), true);
    send_drop(owner.get(), {L"C:\\map.nori"});
    owner.reset();
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}
} // namespace
