#include <algorithm>
#include <chrono>
#include <optional>
#include <vector>

#include <nori/application/loop.hpp>

namespace nori::application
{
loop::loop(configuration config) :
    config_{config},
    stop_requested_{false}
{
}

platform::result<void> loop::run()
{
    using clock = std::chrono::steady_clock;

    std::vector<platform::event> events;
    std::optional<clock::time_point> previous_frame;
    core::fixed_timestep timestep{config_.fixed_timestep};
    core::frame_time time{};

    platform::result<void> exit_result{};
    frame_timer_.reset();
    while (!stop_requested_.load())
    {
        platform::poll_events(events);
        if (!events.empty() && on_events.is_bound() && !stop_requested_.load())
        {
            on_events.execute(events);
        }
        if (stop_requested_.load())
        {
            break;
        }

        const bool has_fixed_update{config_.fixed_timestep.hz != 0 && on_fixed_update.is_bound()};
        if (!has_fixed_update && !on_pre_update.is_bound() && !on_update.is_bound() && !on_render.is_bound())
        {
            if (const auto res{platform::wait_events()}; !res)
            {
                exit_result = res;
                break;
            }
            continue;
        }

        const clock::time_point now{clock::now()};
        if (config_.frame_limit != 0 && previous_frame)
        {
            const clock::duration interval{std::chrono::duration_cast<clock::duration>(std::chrono::seconds{1}) / config_.frame_limit};
            const clock::time_point deadline{*previous_frame + interval};
            if (now < deadline)
            {
                if (const auto res{platform::wait_events_until(deadline)}; !res)
                {
                    exit_result = res;
                    break;
                }
                continue;
            }
            previous_frame = now < deadline + interval ? deadline : now;
        }
        else
        {
            previous_frame = now;
        }

        run_frame(time, timestep);
    }
    stop_requested_.store(false);
    return exit_result;
}

platform::result<void> loop::quit()
{
    stop_requested_.store(true);
    return platform::wake_events();
}

void loop::set_frame_limit(std::uint16_t hz)
{
    config_.frame_limit = hz;
}

void loop::reset_frame_timer()
{
    frame_timer_.reset();
}

void loop::run_frame(core::frame_time& time, core::fixed_timestep& timestep)
{
    time.unscaled_delta_seconds = static_cast<float>(frame_timer_.tick());
    time.unscaled_elapsed_seconds += time.unscaled_delta_seconds;
    time.delta_seconds = config_.max_delta_seconds > 0.0f ? std::min(time.unscaled_delta_seconds, config_.max_delta_seconds) : time.unscaled_delta_seconds;
    time.elapsed_seconds += time.delta_seconds;

    if (on_pre_update.is_bound() && !stop_requested_.load())
    {
        on_pre_update.execute(time);
    }
    timestep.advance(time.delta_seconds);
    while (!stop_requested_.load() && timestep.step())
    {
        if (on_fixed_update.is_bound())
        {
            on_fixed_update.execute(timestep.time());
        }
    }
    if (on_update.is_bound() && !stop_requested_.load())
    {
        on_update.execute(time);
    }
    if (on_render.is_bound() && !stop_requested_.load())
    {
        on_render.execute(timestep.alpha());
    }
}
} // namespace nori::application
