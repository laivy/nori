#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <nori/core/win32.hpp>
#include <nori/platform/console.hpp>
#include <nori/platform/win32.hpp>

#include "../common.hpp"
#include "event_queue.hpp"

namespace
{
class console_reader
{
public:
    explicit console_reader(HANDLE input) :
        input_{input},
        finished_{false},
        worker_{std::bind_front(&console_reader::read_input, this)}
    {
    }

    ~console_reader()
    {
        worker_.request_stop();
        while (WaitForSingleObject(worker_.native_handle(), 0) == WAIT_TIMEOUT)
        {
            CancelSynchronousIo(worker_.native_handle());
            WaitForSingleObject(worker_.native_handle(), 10);
        }
        worker_.join();
        CloseHandle(input_);
    }

    console_reader(const console_reader&) = delete;
    console_reader(console_reader&&) = delete;
    console_reader& operator=(const console_reader&) = delete;
    console_reader& operator=(console_reader&&) = delete;

    void collect(std::vector<nori::platform::event>& out)
    {
        const std::lock_guard lock{mutex_};
        for (std::string& line : lines_)
        {
            out.emplace_back(nori::platform::console_input_event{std::move(line)});
        }
        lines_.clear();
    }

    bool is_finished() const
    {
        return finished_.load();
    }

    bool has_lines() const
    {
        const std::lock_guard lock{mutex_};
        return !lines_.empty();
    }

private:
    void read_input(std::stop_token stop)
    {
        std::wstring line;
        while (!stop.stop_requested())
        {
            wchar_t buffer[512];
            DWORD count{};
            if (!ReadConsoleW(input_, buffer, ARRAYSIZE(buffer), &count, nullptr))
            {
                if (GetLastError() == ERROR_OPERATION_ABORTED)
                {
                    line.clear();
                    continue;
                }
                if (!line.empty())
                {
                    const std::lock_guard lock{mutex_};
                    lines_.push_back(nori::core::utf16_to_utf8(line));
                }
                finished_.store(true);
                static_cast<void>(nori::platform::wake_events());
                return;
            }
            if (count == 0)
            {
                line.clear();
                continue;
            }
            const bool keep_going{nori::platform::consume_console_lines(line, std::wstring_view{buffer, count}, [&](const std::wstring& completed)
            {
                {
                    const std::lock_guard lock{mutex_};
                    lines_.push_back(nori::core::utf16_to_utf8(completed));
                }
                return nori::platform::wake_events().has_value();
            })};
            if (!keep_going)
            {
                finished_.store(true);
                return;
            }
        }
        finished_.store(true);
    }

    HANDLE input_;
    mutable std::mutex mutex_;
    std::vector<std::string> lines_;
    std::atomic<bool> finished_;
    std::jthread worker_;
};

class shutdown_handler
{
public:
    shutdown_handler() :
        listening_{false}
    {
    }

    ~shutdown_handler()
    {
        disable();
    }

    shutdown_handler(const shutdown_handler&) = delete;
    shutdown_handler(shutdown_handler&&) = delete;
    shutdown_handler& operator=(const shutdown_handler&) = delete;
    shutdown_handler& operator=(shutdown_handler&&) = delete;

    nori::platform::result<void> enable()
    {
        if (listening_)
        {
            return {};
        }
        if (!nori::platform::has_console() || !SetConsoleCtrlHandler(handle_control, TRUE))
        {
            return std::unexpected{nori::platform::error_code::shutdown_handler_failed};
        }
        listening_ = true;
        return {};
    }

    void disable()
    {
        if (listening_)
        {
            SetConsoleCtrlHandler(handle_control, FALSE);
            listening_ = false;
            requested_.store(false);
        }
    }

    bool is_active() const
    {
        return listening_;
    }

    bool is_pending() const
    {
        return requested_.load();
    }

    bool consume()
    {
        return requested_.exchange(false);
    }

private:
    static BOOL WINAPI handle_control(DWORD type)
    {
        if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT)
        {
            return FALSE;
        }
        requested_.store(true);
        return nori::platform::wake_events().has_value();
    }

    inline static std::atomic<bool> requested_{false};

    bool listening_;
};

class console_context
{
public:
    bool has_events() const
    {
        return shutdown_.is_pending() || (reader_ && reader_->has_lines());
    }

    void collect_events(std::vector<nori::platform::event>& out)
    {
        if (reader_)
        {
            const bool finished{reader_->is_finished()};
            reader_->collect(out);
            if (finished)
            {
                reader_.reset();
            }
        }
        if (shutdown_.consume())
        {
            out.emplace_back(nori::platform::quit_event{});
        }
    }

    nori::platform::result<void> enable_input()
    {
        reap_finished_reader();
        if (reader_)
        {
            return {};
        }

        const HANDLE input{CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr)};
        if (input == INVALID_HANDLE_VALUE)
        {
            return std::unexpected{nori::platform::error_code::console_unavailable};
        }

        DWORD mode{};
        if (!GetConsoleMode(input, &mode) || !(mode & ENABLE_LINE_INPUT))
        {
            CloseHandle(input);
            return std::unexpected{nori::platform::error_code::console_unavailable};
        }

        reader_.emplace(input);
        return {};
    }

    void disable_input()
    {
        reader_.reset();
    }

    nori::platform::result<void> enable_shutdown()
    {
        return shutdown_.enable();
    }

    void disable_shutdown()
    {
        shutdown_.disable();
    }

    nori::platform::result<void> detach_console()
    {
        reap_finished_reader();
        if (reader_ || shutdown_.is_active())
        {
            return std::unexpected{nori::platform::error_code::console_in_use};
        }
        if (!FreeConsole())
        {
            return std::unexpected{nori::platform::error_code::console_unavailable};
        }
        return {};
    }

private:
    void reap_finished_reader()
    {
        if (!reader_ || !reader_->is_finished())
        {
            return;
        }

        std::vector<nori::platform::event> events;
        reader_->collect(events);
        for (auto& event : events)
        {
            nori::platform::enqueue_event(std::move(event));
        }
        reader_.reset();
    }

    std::optional<console_reader> reader_;
    shutdown_handler shutdown_;
};

console_context& context()
{
    static console_context instance;
    return instance;
}
} // namespace

namespace nori::platform
{
bool has_console_events()
{
    return context().has_events();
}

void collect_console_events(std::vector<event>& out)
{
    context().collect_events(out);
}

bool has_console()
{
    return GetConsoleCP() != 0;
}

result<void> enable_console_input()
{
    return context().enable_input();
}

void disable_console_input()
{
    context().disable_input();
}

result<void> enable_shutdown_events()
{
    return context().enable_shutdown();
}

void disable_shutdown_events()
{
    context().disable_shutdown();
}

result<void> create_console()
{
    if (!AllocConsole())
    {
        return std::unexpected{error_code::console_unavailable};
    }
    return {};
}

result<void> attach_console()
{
    if (!AttachConsole(ATTACH_PARENT_PROCESS))
    {
        return std::unexpected{error_code::console_unavailable};
    }
    return {};
}

result<void> detach_console()
{
    return context().detach_console();
}
} // namespace nori::platform
