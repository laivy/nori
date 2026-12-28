#include <chrono>
#include <csignal>
#include <string>
#include <thread>

#include <fcntl.h>
#include <pty.h>
#include <unistd.h>

#include <gtest/gtest.h>

#include <nori/application.hpp>
#include <nori/platform.hpp>

namespace
{
class linux_console_test : public testing::Test
{
protected:
    void SetUp() override
    {
        writer_ = -1;
        saved_input_ = dup(STDIN_FILENO);
        ASSERT_GE(saved_input_, 0);
    }

    void TearDown() override
    {
        nori::platform::disable_shutdown_events();
        nori::platform::disable_console_input();
        if (writer_ >= 0)
        {
            close(writer_);
        }
        if (saved_input_ >= 0)
        {
            EXPECT_EQ(dup2(saved_input_, STDIN_FILENO), STDIN_FILENO);
            close(saved_input_);
        }
    }

    void redirect_input(int reader, int writer)
    {
        writer_ = writer;
        ASSERT_EQ(dup2(reader, STDIN_FILENO), STDIN_FILENO);
        close(reader);
    }

    void send(const std::string& text)
    {
        ASSERT_EQ(write(writer_, text.data(), text.size()), static_cast<ssize_t>(text.size()));
    }

    int saved_input_;
    int writer_;
};

TEST_F(linux_console_test, runs_a_console_server_until_a_terminal_command_stops_it)
{
    int master;
    int slave;
    ASSERT_EQ(openpty(&master, &slave, nullptr, nullptr, nullptr), 0);
    redirect_input(slave, master);
    ASSERT_TRUE(nori::platform::has_console());
    ASSERT_TRUE(nori::platform::enable_console_input());
    ASSERT_TRUE(nori::platform::enable_console_input());

    nori::application::loop server{{}};
    std::string command;
    server.on_events.bind([&command, &server](std::span<const nori::platform::event> events)
    {
        ASSERT_EQ(events.size(), 1u);
        command = std::get<nori::platform::console_input_event>(events.front()).text;
        EXPECT_TRUE(server.quit());
    });
    const std::jthread sender{[this]()
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
        send("종료\n");
    }};
    ASSERT_TRUE(server.run());
    EXPECT_EQ(command, "종료");
}

TEST_F(linux_console_test, preserves_partial_lines_and_stops_polling_after_pipe_eof)
{
    int ends[2];
    ASSERT_EQ(pipe(ends), 0);
    redirect_input(ends[0], ends[1]);
    EXPECT_FALSE(nori::platform::has_console());
    const int flags{fcntl(STDIN_FILENO, F_GETFL)};
    ASSERT_TRUE(nori::platform::enable_console_input());
    EXPECT_EQ(fcntl(STDIN_FILENO, F_GETFL), flags);

    std::vector<nori::platform::event> events;
    send("sta");
    nori::platform::poll_events(events);
    EXPECT_TRUE(events.empty());
    send("tus\r\n\n종료");
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(std::get<nori::platform::console_input_event>(events[0]).text, "status");
    EXPECT_TRUE(std::get<nori::platform::console_input_event>(events[1]).text.empty());

    close(writer_);
    writer_ = -1;
    nori::platform::poll_events(events);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(std::get<nori::platform::console_input_event>(events[0]).text, "종료");
    nori::platform::poll_events(events);
    EXPECT_TRUE(events.empty());
}

TEST_F(linux_console_test, delivers_shutdown_signals_once_and_restores_the_previous_handler)
{
    struct sigaction previous{};
    ASSERT_EQ(sigaction(SIGINT, nullptr, &previous), 0);
    ASSERT_TRUE(nori::platform::enable_shutdown_events());
    ASSERT_TRUE(nori::platform::enable_shutdown_events());
    std::vector<nori::platform::event> events;
    for (const int number : {SIGINT, SIGTERM})
    {
        ASSERT_EQ(std::raise(number), 0);
        ASSERT_TRUE(nori::platform::wait_events());
        nori::platform::poll_events(events);
        ASSERT_EQ(events.size(), 1u);
        EXPECT_TRUE(std::holds_alternative<nori::platform::quit_event>(events.front()));
        nori::platform::poll_events(events);
        EXPECT_TRUE(events.empty());
    }
    nori::platform::disable_shutdown_events();
    struct sigaction current{};
    ASSERT_EQ(sigaction(SIGINT, nullptr, &current), 0);
    EXPECT_EQ(current.sa_handler, previous.sa_handler);
}

TEST_F(linux_console_test, wakes_a_waiting_server_when_another_thread_receives_sigterm)
{
    ASSERT_TRUE(nori::platform::enable_shutdown_events());
    nori::application::loop server{{}};
    bool received_quit{};
    server.on_events.bind([&received_quit, &server](std::span<const nori::platform::event> events)
    {
        received_quit = std::holds_alternative<nori::platform::quit_event>(events.front());
        EXPECT_TRUE(server.quit());
    });
    const std::jthread sender{[]()
    {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
        EXPECT_EQ(std::raise(SIGTERM), 0);
    }};
    ASSERT_TRUE(server.run());
    EXPECT_TRUE(received_quit);
}
} // namespace
