#include <algorithm>
#include <cmath>

#include <nori/core/fixed_timestep.hpp>

namespace nori::core
{
fixed_timestep::fixed_timestep(configuration config) :
    config_{config},
    remaining_ticks_{0.0},
    pending_steps_{0},
    tick_{0}
{
}

void fixed_timestep::advance(float frame_delta_seconds)
{
    if (config_.hz == 0 || !std::isfinite(frame_delta_seconds) || frame_delta_seconds < 0.0f)
    {
        return;
    }

    const double ticks{remaining_ticks_ + static_cast<double>(frame_delta_seconds) * config_.hz};
    const double whole_ticks{std::floor(ticks)};
    pending_steps_ = static_cast<std::uint32_t>(std::min<double>(whole_ticks, config_.max_steps));
    remaining_ticks_ = config_.backlog == backlog_policy::preserve ? ticks : pending_steps_ + (ticks - whole_ticks);
}

bool fixed_timestep::step()
{
    if (pending_steps_ == 0)
    {
        return false;
    }

    --pending_steps_;
    remaining_ticks_ -= 1.0;
    ++tick_;
    return true;
}

void fixed_timestep::reset()
{
    remaining_ticks_ = 0.0;
    pending_steps_ = 0;
    tick_ = 0;
}

fixed_time fixed_timestep::time() const
{
    if (config_.hz == 0)
    {
        return {};
    }

    return fixed_time{
        .tick = tick_,
        .elapsed_seconds = static_cast<double>(tick_) / config_.hz,
        .delta_seconds = 1.0f / config_.hz
    };
}

float fixed_timestep::alpha() const
{
    return static_cast<float>(std::min(remaining_ticks_, 1.0));
}
} // namespace nori::core
