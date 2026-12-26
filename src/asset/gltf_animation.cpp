#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "error.hpp"
#include "gltf_common.hpp"

namespace
{
constexpr std::size_t maximum_animation_frames{100000};

struct channel
{
    std::uint32_t node;
    cgltf_animation_path_type path;
    cgltf_interpolation_type interpolation;
    std::vector<float> times;
    std::vector<std::array<float, 4>> values;
};

void sample(const channel& track, float time, nori::resource::model::transform& pose)
{
    const auto upper{std::ranges::upper_bound(track.times, time)};
    const std::size_t end{static_cast<std::size_t>(upper - track.times.begin())};
    const std::size_t a{end ? end - 1 : 0};
    const std::size_t b{std::min(end, track.times.size() - 1)};
    const float duration{track.times[b] - track.times[a]};
    const float t{duration > 0 ? (time - track.times[a]) / duration : 0};
    const std::vector<std::array<float, 4>>& values{track.values};
    std::array<float, 4> value{};
    if (track.interpolation == cgltf_interpolation_type_cubic_spline)
    {
        const float h{t * t * (3 - 2 * t)};
        for (std::size_t i{}; i < 4; ++i)
        {
            value[i] = (1 - h) * values[3 * a + 1][i] + h * values[3 * b + 1][i] + duration * t * (1 - t) * ((1 - t) * values[3 * a + 2][i] - t * values[3 * b][i]);
        }
    }
    else if (track.interpolation == cgltf_interpolation_type_step)
    {
        value = values[a];
    }
    else if (track.path == cgltf_animation_path_type_rotation)
    {
        const auto rotation = [](const std::array<float, 4>& v)
        {
            return nori::asset::gltf::to_left_handed_quat(v[0], v[1], v[2], v[3]);
        };
        pose.rotation = slerp(rotation(values[a]), rotation(values[b]), t);
        return;
    }
    else
    {
        for (std::size_t i{}; i < 3; ++i)
        {
            value[i] = std::lerp(values[a][i], values[b][i], t);
        }
    }
    if (track.path == cgltf_animation_path_type_rotation)
    {
        pose.rotation = normalize(nori::asset::gltf::to_left_handed_quat(value[0], value[1], value[2], value[3]));
    }
    else if (track.path == cgltf_animation_path_type_translation)
    {
        pose.translation = nori::asset::gltf::to_left_handed_vec3(value[0], value[1], value[2]);
    }
    else
    {
        pose.scale = {value[0], value[1], value[2]};
    }
}
} // namespace

namespace nori::asset::gltf
{
result<resource::model::animation> cook_animation(const cgltf_animation& clip, const cgltf_data& data, std::span<const std::uint32_t> node_indices, std::span<const resource::model::node> nodes)
{
    std::vector<channel> tracks;
    float duration{};
    for (const auto& source : items(clip.channels, clip.channels_count))
    {
        const cgltf_animation_sampler& sampler{*source.sampler};
        const cgltf_accessor& input{*sampler.input};
        const cgltf_accessor& output{*sampler.output};
        if (!source.target_node || source.target_path < cgltf_animation_path_type_translation || source.target_path > cgltf_animation_path_type_scale)
        {
            return fail(error_code::unsupported_format, "only TRS animation channels are supported");
        }
        if (input.type != cgltf_type_scalar || output.type != (source.target_path == cgltf_animation_path_type_rotation ? cgltf_type_vec4 : cgltf_type_vec3) || output.count != input.count * (sampler.interpolation == cgltf_interpolation_type_cubic_spline ? 3u : 1u))
        {
            return fail(error_code::invalid_format, "invalid animation sampler");
        }
        channel track{.node = node_indices[index_of(source.target_node, data.nodes)], .path = source.target_path, .interpolation = sampler.interpolation};
        for (std::size_t i{}; i < input.count; ++i)
        {
            float time{};
            if (!cgltf_accessor_read_float(&input, i, &time, 1) || !std::isfinite(time) || time < 0 || (i && time <= track.times.back()))
            {
                return fail(error_code::invalid_format, "invalid animation time");
            }
            track.times.push_back(time);
        }
        duration = std::max(duration, track.times.back());
        track.values.resize(output.count);
        for (std::size_t i{}; i < output.count; ++i)
        {
            if (!cgltf_accessor_read_float(&output, i, track.values[i].data(), 4))
            {
                return fail(error_code::invalid_format, "invalid animation value");
            }
        }
        tracks.push_back(std::move(track));
    }
    constexpr float rate{30};
    const float intervals{std::ceil(duration * rate)};
    if (tracks.empty() || intervals >= maximum_animation_frames || nodes.size() > max_u32 / sizeof(resource::model::transform) / (1 + static_cast<std::size_t>(intervals)))
    {
        return fail(error_code::invalid_format, "empty or oversized animation");
    }
    const std::uint32_t frames{static_cast<std::uint32_t>(intervals) + 1};
    resource::model::animation animation{
        .name = clip.name ? clip.name : "",
        .frames_per_second = duration > 0 ? intervals / duration : rate,
        .frame_count = frames
    };
    animation.local_transforms.reserve(nodes.size() * frames);
    for (std::uint32_t frame{}; frame < frames; ++frame)
    {
        const std::size_t offset{animation.local_transforms.size()};
        for (const auto& node : nodes)
        {
            animation.local_transforms.push_back(node.local_transform);
        }
        const float time{frames > 1 ? duration * (static_cast<float>(frame) / intervals) : 0};
        for (const auto& track : tracks)
        {
            sample(track, time, animation.local_transforms[offset + track.node]);
        }
    }
    return animation;
}
} // namespace nori::asset::gltf
