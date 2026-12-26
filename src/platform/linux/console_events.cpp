#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <nori/platform/console.hpp>
#include <nori/platform/event.hpp>

#include "../common.hpp"

namespace
{
int detach_from_stdio(int descriptor)
{
    if (descriptor < 0 || descriptor > STDERR_FILENO)
    {
        return descriptor;
    }

    const int moved{fcntl(descriptor, F_DUPFD_CLOEXEC, STDERR_FILENO + 1)};
    close(descriptor);
    return moved;
}

bool write_wake(int descriptor)
{
    if (descriptor < 0)
    {
        return false;
    }

    const std::uint64_t value{1};
    ssize_t count;
    do
    {
        count = write(descriptor, &value, sizeof(value));
    } while (count < 0 && errno == EINTR);
    return count == sizeof(value) || (count < 0 && errno == EAGAIN);
}

class unique_fd
{
public:
    unique_fd() :
        descriptor_{-1}
    {
    }

    explicit unique_fd(int descriptor) :
        descriptor_{descriptor}
    {
    }

    ~unique_fd()
    {
        reset();
    }

    unique_fd(const unique_fd&) = delete;
    unique_fd(unique_fd&&) = delete;
    unique_fd& operator=(const unique_fd&) = delete;
    unique_fd& operator=(unique_fd&&) = delete;

    int get() const
    {
        return descriptor_;
    }

    bool is_valid() const
    {
        return descriptor_ >= 0;
    }

    void reset(int descriptor = -1)
    {
        if (descriptor_ >= 0)
        {
            close(descriptor_);
        }
        descriptor_ = descriptor;
    }

private:
    int descriptor_;
};

class wake_signal
{
public:
    wake_signal() :
        descriptor_{detach_from_stdio(eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC))}
    {
    }

    int fd() const
    {
        return descriptor_.get();
    }

    bool notify() const
    {
        return write_wake(descriptor_.get());
    }

    nori::platform::result<void> drain() const
    {
        std::uint64_t value;
        if (read(descriptor_.get(), &value, sizeof(value)) < 0 && errno != EINTR && errno != EAGAIN)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        return {};
    }

private:
    unique_fd descriptor_;
};

class wait_timer
{
public:
    nori::platform::result<int> arm(std::chrono::nanoseconds remaining)
    {
        if (!descriptor_.is_valid())
        {
            descriptor_.reset(detach_from_stdio(timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC)));
            if (!descriptor_.is_valid())
            {
                return std::unexpected{nori::platform::error_code::event_wait_failed};
            }
        }

        const std::chrono::seconds whole_seconds{std::chrono::duration_cast<std::chrono::seconds>(remaining)};
        const std::chrono::nanoseconds fractional_nanoseconds{remaining - whole_seconds};
        itimerspec spec{};
        spec.it_value.tv_sec = static_cast<time_t>(whole_seconds.count());
        spec.it_value.tv_nsec = static_cast<long>(fractional_nanoseconds.count());
        if (timerfd_settime(descriptor_.get(), 0, &spec, nullptr) < 0)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        return descriptor_.get();
    }

    void disarm() const
    {
        if (descriptor_.is_valid())
        {
            const itimerspec spec{};
            timerfd_settime(descriptor_.get(), 0, &spec, nullptr);
        }
    }

private:
    unique_fd descriptor_;
};

class console_input
{
public:
    nori::platform::result<void> enable()
    {
        if (descriptor_.is_valid())
        {
            return {};
        }
        const int flags{fcntl(STDIN_FILENO, F_GETFL)};
        if (flags < 0 || (flags & O_ACCMODE) == O_WRONLY)
        {
            return std::unexpected{nori::platform::error_code::console_unavailable};
        }
        const int opened{nori::platform::has_console() ? detach_from_stdio(open("/proc/self/fd/0", O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOCTTY)) : fcntl(STDIN_FILENO, F_DUPFD_CLOEXEC, STDERR_FILENO + 1)};
        if (opened < 0)
        {
            return std::unexpected{nori::platform::error_code::console_unavailable};
        }
        descriptor_.reset(opened);
        return {};
    }

    void disable()
    {
        descriptor_.reset();
        line_.clear();
    }

    void collect(std::vector<nori::platform::event>& out)
    {
        if (!descriptor_.is_valid())
        {
            return;
        }
        pollfd descriptor{descriptor_.get(), POLLIN, 0};
        if (poll(&descriptor, 1, 0) <= 0)
        {
            return;
        }
        char buffer[4096];
        const ssize_t count{read(descriptor_.get(), buffer, sizeof(buffer))};
        if (count <= 0)
        {
            if (count < 0 && (errno == EINTR || errno == EAGAIN))
            {
                return;
            }
            if (count == 0 && !line_.empty())
            {
                out.emplace_back(nori::platform::console_input_event{std::move(line_)});
            }
            disable();
            return;
        }

        nori::platform::consume_console_lines(line_, std::string_view{buffer, static_cast<std::size_t>(count)}, [&](std::string& completed)
        {
            out.emplace_back(nori::platform::console_input_event{std::move(completed)});
            return true;
        });
    }

    int fd() const
    {
        return descriptor_.get();
    }

private:
    unique_fd descriptor_;
    std::string line_;
};

class shutdown_handler
{
public:
    shutdown_handler() :
        listening_{false},
        previous_interrupt_{},
        previous_terminate_{}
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

    nori::platform::result<void> enable(int wake_fd)
    {
        if (listening_)
        {
            return {};
        }
        if (wake_fd < 0)
        {
            return std::unexpected{nori::platform::error_code::shutdown_handler_failed};
        }

        wake_fd_.store(wake_fd);
        struct sigaction action{};
        action.sa_handler = handle_signal;
        sigemptyset(&action.sa_mask);
        action.sa_flags = SA_RESTART;
        if (sigaction(SIGINT, &action, &previous_interrupt_) != 0)
        {
            wake_fd_.store(-1);
            return std::unexpected{nori::platform::error_code::shutdown_handler_failed};
        }
        if (sigaction(SIGTERM, &action, &previous_terminate_) != 0)
        {
            sigaction(SIGINT, &previous_interrupt_, nullptr);
            wake_fd_.store(-1);
            return std::unexpected{nori::platform::error_code::shutdown_handler_failed};
        }
        listening_ = true;
        return {};
    }

    void disable()
    {
        if (listening_)
        {
            sigaction(SIGINT, &previous_interrupt_, nullptr);
            sigaction(SIGTERM, &previous_terminate_, nullptr);
            listening_ = false;
            wake_fd_.store(-1);
            requested_.store(false);
        }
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
    static void handle_signal(int)
    {
        const int saved_errno{errno};
        requested_.store(true);
        write_wake(wake_fd_.load());
        errno = saved_errno;
    }

    static_assert(std::atomic<bool>::is_always_lock_free);
    static_assert(std::atomic<int>::is_always_lock_free);
    inline static std::atomic<bool> requested_{false};
    inline static std::atomic<int> wake_fd_{-1};

    bool listening_;
    struct sigaction previous_interrupt_;
    struct sigaction previous_terminate_;
};

class event_context
{
public:
    nori::platform::result<void> enable_console_input()
    {
        return console_.enable();
    }

    void disable_console_input()
    {
        console_.disable();
    }

    nori::platform::result<void> enable_shutdown_events()
    {
        return shutdown_.enable(wake_.fd());
    }

    void disable_shutdown_events()
    {
        shutdown_.disable();
    }

    void poll_events(std::vector<nori::platform::event>& out)
    {
        out.clear();
        console_.collect(out);
        if (shutdown_.consume())
        {
            out.emplace_back(nori::platform::quit_event{});
        }
    }

    nori::platform::result<void> wait_events()
    {
        if (shutdown_.is_pending())
        {
            return {};
        }

        const int wake_fd{wake_.fd()};
        if (wake_fd < 0)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }

        std::array descriptors{
            pollfd{wake_fd, POLLIN, 0},
            pollfd{console_.fd(), POLLIN, 0},
        };
        return poll_descriptors(descriptors);
    }

    nori::platform::result<void> wait_events_until(std::chrono::steady_clock::time_point deadline)
    {
        if (shutdown_.is_pending())
        {
            return {};
        }

        const std::chrono::steady_clock::time_point now{std::chrono::steady_clock::now()};
        if (deadline <= now)
        {
            return {};
        }

        const int wake_fd{wake_.fd()};
        if (wake_fd < 0)
        {
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }

        const std::chrono::nanoseconds remaining{std::chrono::ceil<std::chrono::nanoseconds>(deadline - now)};
        const auto timer_fd{timer_.arm(remaining)};
        if (!timer_fd)
        {
            return std::unexpected{timer_fd.error()};
        }

        std::array descriptors{
            pollfd{wake_fd, POLLIN, 0},
            pollfd{console_.fd(), POLLIN, 0},
            pollfd{*timer_fd, POLLIN, 0},
        };
        const nori::platform::result<void> res{poll_descriptors(descriptors)};
        timer_.disarm();
        return res;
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
    nori::platform::result<void> poll_descriptors(std::span<pollfd> descriptors) const
    {
        if (poll(descriptors.data(), static_cast<nfds_t>(descriptors.size()), -1) < 0)
        {
            if (errno == EINTR)
            {
                return {};
            }
            return std::unexpected{nori::platform::error_code::event_wait_failed};
        }
        if (descriptors[0].revents & POLLIN)
        {
            return wake_.drain();
        }
        return {};
    }

    wake_signal wake_;
    wait_timer timer_;
    console_input console_;
    shutdown_handler shutdown_;
};

event_context& context()
{
    static event_context instance;
    return instance;
}
} // namespace

namespace nori::platform
{
bool has_console()
{
    return isatty(STDIN_FILENO) != 0;
}

result<void> enable_console_input()
{
    return context().enable_console_input();
}

void disable_console_input()
{
    context().disable_console_input();
}

result<void> enable_shutdown_events()
{
    return context().enable_shutdown_events();
}

void disable_shutdown_events()
{
    context().disable_shutdown_events();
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
