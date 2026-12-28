#include <array>
#include <chrono>
#include <ratio>
#include <utility>
#include <vector>

#include <Windows.h>

#include "event_queue.hpp"

namespace
{
class unique_handle
{
public:
    unique_handle() :
        handle_{nullptr}
    {
    }

    explicit unique_handle(HANDLE handle) :
        handle_{handle}
    {
    }

    ~unique_handle()
    {
        reset();
    }

    unique_handle(const unique_handle&) = delete;
    unique_handle(unique_handle&&) = delete;
    unique_handle& operator=(const unique_handle&) = delete;
    unique_handle& operator=(unique_handle&&) = delete;

    HANDLE get() const
    {
        return handle_;
    }

    bool is_valid() const
    {
        return handle_ != nullptr;
    }

    void reset(HANDLE handle = nullptr)
    {
        if (handle_)
        {
            CloseHandle(handle_);
        }
        handle_ = handle;
    }

private:
    HANDLE handle_;
};

class wake_signal
{
public:
    wake_signal() :
        handle_{CreateEventW(nullptr, FALSE, FALSE, nullptr)}
    {
    }

    HANDLE handle() const
    {
        return handle_.get();
    }

    bool notify() const
    {
        return handle_.is_valid() && SetEvent(handle_.get()) != FALSE;
    }

private:
    unique_handle handle_;
};

class wait_timer
{
public:
    nori::platform::result<HANDLE> arm(std::chrono::steady_clock::duration remaining)
    {
        if (!handle_.is_valid())
        {
            handle_.reset(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS));
            if (!handle_.is_valid())
            {
                return std::unexpected{nori::platform::error_code::event_wait_failed};
            }
        }

        using hundreds_of_nanoseconds = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;
        const hundreds_of_nanoseconds due{std::chrono::ceil<hundreds_of_nanoseconds>(remaining)};
        LARGE_INTEGER due_time{};
        due_time.QuadPart = -due.count();
        if (!SetWaitableTimer(handle_.get(), &due_time, 0, nullptr, nullptr, FALSE))
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        return handle_.get();
    }

    void disarm() const
    {
        if (handle_.is_valid())
        {
            CancelWaitableTimer(handle_.get());
        }
    }

private:
    unique_handle handle_;
};

class event_context
{
public:
    void enqueue_event(nori::platform::event value)
    {
        pending_events_.push_back(std::move(value));
    }

    void discard_window_events(nori::platform::window_handle window)
    {
        std::erase_if(pending_events_, [&](const nori::platform::event& value)
        {
            return std::visit([&](const auto& item)
            {
                if constexpr (requires { item.window; })
                {
                    return item.window == window;
                }
                else
                {
                    return false;
                }
            }, value);
        });
    }

    void poll_events(std::vector<nori::platform::event>& out)
    {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                enqueue_event(nori::platform::quit_event{});
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        out.clear();
        out.swap(pending_events_);
        nori::platform::collect_console_events(out);
    }

    nori::platform::result<void> wait_events() const
    {
        if (has_pending_events())
        {
            return {};
        }

        const HANDLE wake_handle{wake_.handle()};
        if (!wake_handle || MsgWaitForMultipleObjectsEx(1, &wake_handle, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        return {};
    }

    nori::platform::result<void> wait_events_until(std::chrono::steady_clock::time_point deadline)
    {
        if (has_pending_events())
        {
            return {};
        }

        const std::chrono::steady_clock::time_point now{std::chrono::steady_clock::now()};
        if (deadline <= now)
        {
            return {};
        }

        const HANDLE wake_handle{wake_.handle()};
        if (!wake_handle)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }

        const auto timer_handle{timer_.arm(deadline - now)};
        if (!timer_handle)
        {
            return std::unexpected{timer_handle.error()};
        }

        const std::array handles{wake_handle, *timer_handle};
        const DWORD wait_result{MsgWaitForMultipleObjectsEx(static_cast<DWORD>(handles.size()), handles.data(), INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE)};
        timer_.disarm();
        if (wait_result == WAIT_FAILED)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        return {};
    }

    nori::platform::result<void> wake_events() const
    {
        if (!wake_.notify())
        {
            return std::unexpected{nori::platform::error_code::event_wake_failed};
        }
        return {};
    }

private:
    bool has_pending_events() const
    {
        return !pending_events_.empty() || nori::platform::has_console_events();
    }

    wake_signal wake_;
    wait_timer timer_;
    std::vector<nori::platform::event> pending_events_;
};

event_context& context()
{
    static event_context instance;
    return instance;
}
} // namespace

namespace nori::platform
{
void enqueue_event(event value)
{
    context().enqueue_event(std::move(value));
}

void discard_window_events(window_handle window)
{
    context().discard_window_events(window);
}

void poll_events(std::vector<event>& out)
{
    context().poll_events(out);
}

result<void> wait_events()
{
    return context().wait_events();
}

result<void> wait_events_until(std::chrono::steady_clock::time_point deadline)
{
    return context().wait_events_until(deadline);
}

result<void> wake_events()
{
    return context().wake_events();
}
} // namespace nori::platform
