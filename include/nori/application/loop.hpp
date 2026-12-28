#pragma once
#include <atomic>
#include <cstdint>
#include <span>

#include <nori/core/delegate.hpp>
#include <nori/core/fixed_timestep.hpp>
#include <nori/core/time.hpp>
#include <nori/core/timer.hpp>
#include <nori/platform/error_code.hpp>
#include <nori/platform/event.hpp>

namespace nori::application
{
class loop
{
public:
    struct configuration
    {
        std::uint16_t frame_limit;
        float max_delta_seconds;
        core::fixed_timestep::configuration fixed_timestep;
    };

    explicit loop(configuration config);

    loop(const loop&) = delete;
    loop& operator=(const loop&) = delete;

    platform::result<void> run();
    platform::result<void> quit();

    void set_frame_limit(std::uint16_t hz);
    void reset_frame_timer();

    core::delegate<void(std::span<const platform::event>)> on_events;
    core::delegate<void(core::frame_time)> on_pre_update;
    core::delegate<void(core::fixed_time)> on_fixed_update;
    core::delegate<void(core::frame_time)> on_update;
    core::delegate<void(float)> on_render;

private:
    void run_frame(core::frame_time& time, core::fixed_timestep& timestep);

    configuration config_;
    core::timer frame_timer_;
    std::atomic<bool> stop_requested_;
};
} // namespace nori::application
