#pragma once
#include <cstdint>

#include <nori/core/time.hpp>

namespace nori::core
{
class fixed_timestep
{
public:
    enum class backlog_policy
    {
        preserve,
        discard
    };

    struct configuration
    {
        std::uint16_t hz;
        std::uint32_t max_steps;
        backlog_policy backlog;
    };

    explicit fixed_timestep(configuration config);

    void advance(float frame_delta_seconds);
    bool step();
    void reset();

    fixed_time time() const;
    float alpha() const;

private:
    configuration config_;
    double remaining_ticks_;
    std::uint32_t pending_steps_;
    std::uint64_t tick_;
};
} // namespace nori::core
