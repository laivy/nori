#include <chrono>
#include <string>

#include <gtest/gtest.h>

#include <nori/platform.hpp>
#include <nori/platform/win32.hpp>

namespace
{
void check_console()
{
    ASSERT_TRUE(nori::platform::has_console());
    DWORD process{};
    ASSERT_EQ(GetConsoleProcessList(&process, 1), 1u);
    ASSERT_EQ(process, GetCurrentProcessId());
    ASSERT_TRUE(nori::platform::enable_shutdown_events());
    ASSERT_TRUE(nori::platform::enable_console_input());
    EXPECT_EQ(nori::platform::detach_console(), std::unexpected{nori::platform::error_code::console_in_use});

    const HANDLE input{CreateFileW(L"CONIN$", GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr)};
    ASSERT_NE(input, INVALID_HANDLE_VALUE);
    INPUT_RECORD records[2]{};
    for (auto& record : records)
    {
        record.EventType = KEY_EVENT;
        record.Event.KeyEvent.bKeyDown = TRUE;
        record.Event.KeyEvent.wRepeatCount = 1;
    }
    records[0].Event.KeyEvent.uChar.UnicodeChar = L'한';
    records[1].Event.KeyEvent.wVirtualKeyCode = VK_RETURN;
    records[1].Event.KeyEvent.uChar.UnicodeChar = L'\r';
    DWORD written{};
    ASSERT_TRUE(WriteConsoleInputW(input, records, ARRAYSIZE(records), &written));
    CloseHandle(input);

    std::vector<nori::platform::event> events;
    const std::chrono::steady_clock::time_point deadline{std::chrono::steady_clock::now() + std::chrono::seconds{5}};
    while (events.empty() && std::chrono::steady_clock::now() < deadline)
    {
        ASSERT_TRUE(nori::platform::wait_events_until(deadline));
        nori::platform::poll_events(events);
    }
    ASSERT_EQ(events.size(), 1u);
    ASSERT_TRUE(std::holds_alternative<nori::platform::console_input_event>(events.front()));
    EXPECT_EQ(std::get<nori::platform::console_input_event>(events.front()).text, "한");
    nori::platform::disable_console_input();
    ASSERT_TRUE(GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, 0));
    do
    {
        ASSERT_TRUE(nori::platform::wait_events_until(deadline));
        nori::platform::poll_events(events);
    } while (events.empty() && std::chrono::steady_clock::now() < deadline);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<nori::platform::quit_event>(events.front()));
    nori::platform::disable_shutdown_events();
    ASSERT_TRUE(nori::platform::detach_console());
    EXPECT_FALSE(nori::platform::has_console());
    EXPECT_FALSE(nori::platform::enable_console_input());
}

TEST(console_test, reads_lines_and_shutdown_in_an_isolated_console)
{
    if (std::wstring_view{GetCommandLineW()}.contains(L"--isolated-console"))
    {
        check_console();
        return;
    }

    wchar_t path[MAX_PATH]{};
    ASSERT_LT(GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)), ARRAYSIZE(path));
    std::wstring command{L"\""};
    command += path;
    command += L"\" --isolated-console --gtest_filter=console_test.*";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    ASSERT_TRUE(CreateProcessW(path, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child));
    CloseHandle(child.hThread);
    const DWORD status{WaitForSingleObject(child.hProcess, 10000)};
    if (status == WAIT_TIMEOUT)
    {
        TerminateProcess(child.hProcess, 1);
    }
    DWORD exit_code{};
    EXPECT_TRUE(GetExitCodeProcess(child.hProcess, &exit_code));
    CloseHandle(child.hProcess);
    EXPECT_EQ(status, WAIT_OBJECT_0);
    EXPECT_EQ(exit_code, 0u);
}
} // namespace
