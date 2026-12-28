#include <array>

#include <Windows.h>
#include <imm.h>

#include <gtest/gtest.h>

#include <nori/platform.hpp>
#include <nori/platform/win32.hpp>

#include "../../src/platform/win32/text_input.hpp"

namespace
{
TEST(text_input_test, starts_stops_and_restores_character_input_per_window)
{
    const nori::platform::unique_window_handle first{nori::platform::create_window({.title = "First", .size = {320, 240}})};
    const nori::platform::unique_window_handle second{nori::platform::create_window({.title = "Second", .size = {320, 240}})};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    const nori::platform::window_handle id{first.get()};
    const HWND hwnd{nori::platform::native_window_handle(id)};
    nori::platform::start_text_input(id);
    SendMessageW(hwnd, WM_CHAR, 0xD83D, 0);
    nori::platform::stop_text_input(id);
    nori::platform::stop_text_input(id);
    SendMessageW(hwnd, WM_CHAR, L'X', 0);
    SendMessageW(nori::platform::native_window_handle(second.get()), WM_CHAR, L'가', 0);
    nori::platform::start_text_input(id);
    nori::platform::start_text_input(id);
    SendMessageW(hwnd, WM_CHAR, 0xDE00, 0);
    SendMessageW(hwnd, WM_CHAR, L'한', 0);
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[0]).window, second.get());
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[0]).codepoint, U'가');
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[1]).window, id);
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[1]).codepoint, U'한');
}

TEST(text_input_test, replaces_korean_composition_and_commits_before_the_next_syllable)
{
    const nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    nori::platform::text_input input{owner.get()};
    input.start();
    input.update_composition({}, L"ㅎ", 1, {});
    input.update_composition({}, L"한", 1, {});
    input.update_composition(L"한", L"ㄱ", 1, {});
    input.update_composition(L"글", {}, 0, {});
    LPARAM flags{};
    EXPECT_TRUE(input.handle_ime(WM_IME_ENDCOMPOSITION, flags));
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 7u);
    EXPECT_EQ(std::get<nori::platform::text_editing_event>(events[0]).window, owner.get());
    EXPECT_EQ(std::get<nori::platform::text_editing_event>(events[0]).text, "ㅎ");
    EXPECT_EQ(std::get<nori::platform::text_editing_event>(events[1]).text, "한");
    EXPECT_TRUE(std::get<nori::platform::text_editing_event>(events[2]).text.empty());
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[3]).codepoint, U'한');
    EXPECT_EQ(std::get<nori::platform::text_editing_event>(events[4]).text, "ㄱ");
    EXPECT_TRUE(std::get<nori::platform::text_editing_event>(events[5]).text.empty());
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[6]).codepoint, U'글');
}

TEST(text_input_test, counts_codepoints_for_cursor_and_selection_and_clears_on_reset)
{
    const nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    nori::platform::text_input input{owner.get()};
    input.start();
    constexpr std::array<BYTE, 4> attributes{ATTR_INPUT, ATTR_TARGET_CONVERTED, ATTR_TARGET_CONVERTED, ATTR_INPUT};
    input.update_composition({}, L"가\U0001F600나", 3, attributes);
    input.reset();
    input.reset();
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 2u);
    const nori::platform::text_editing_event& edit{std::get<nori::platform::text_editing_event>(events.front())};
    EXPECT_EQ(edit.text, "가\U0001F600나");
    EXPECT_EQ(edit.cursor, 2u);
    EXPECT_EQ(edit.selection_start, 1u);
    EXPECT_EQ(edit.selection_length, 1u);
    EXPECT_TRUE(std::get<nori::platform::text_editing_event>(events.back()).text.empty());
}

TEST(text_input_test, cancels_uncommitted_text_on_stop_and_accepts_new_input_after_restart)
{
    const nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    nori::platform::text_input input{owner.get()};
    input.start();
    input.update_composition({}, L"ㄱ", 1, {});
    input.stop();
    LPARAM flags{};
    EXPECT_TRUE(input.handle_ime(WM_IME_ENDCOMPOSITION, flags));
    input.start();
    input.update_composition(L"나\U0001F600", {}, 0, {});
    EXPECT_TRUE(input.handle_ime(WM_IME_CHAR, flags));
    std::vector<nori::platform::event> events;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 4u);
    EXPECT_EQ(std::get<nori::platform::text_editing_event>(events[0]).text, "ㄱ");
    EXPECT_TRUE(std::get<nori::platform::text_editing_event>(events[1]).text.empty());
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[2]).codepoint, U'나');
    EXPECT_EQ(std::get<nori::platform::text_input_event>(events[3]).codepoint, U'\U0001F600');
}

TEST(text_input_test, places_candidates_at_the_caret_outside_the_input_area)
{
    const nori::platform::unique_window_handle owner{nori::platform::create_window({.title = "Nori", .size = {320, 240}})};
    ASSERT_TRUE(owner);
    const nori::platform::window_handle id{owner.get()};
    const HWND hwnd{nori::platform::native_window_handle(id)};
    nori::platform::stop_text_input(id);
    nori::platform::set_text_input_area(id, {12, 60}, {200, 24}, 40);
    nori::platform::start_text_input(id);
    SendMessageW(hwnd, WM_IME_STARTCOMPOSITION, 0, 0);
    const HIMC context{ImmGetContext(hwnd)};
    if (!context)
    {
        GTEST_SKIP() << "No IME context";
    }
    CANDIDATEFORM candidate{};
    const BOOL queried{ImmGetCandidateWindow(context, 0, &candidate)};
    ImmReleaseContext(hwnd, context);
    ASSERT_TRUE(queried);
    EXPECT_EQ(candidate.dwStyle, CFS_EXCLUDE);
    EXPECT_EQ(candidate.ptCurrentPos.x, 52);
    EXPECT_EQ(candidate.ptCurrentPos.y, 60);
    EXPECT_EQ(candidate.rcArea.left, 12);
    EXPECT_EQ(candidate.rcArea.bottom, 84);
    EXPECT_EQ(candidate.rcArea.right, 212);
    SendMessageW(hwnd, WM_IME_ENDCOMPOSITION, 0, 0);
    nori::platform::stop_text_input(id);
}
} // namespace
