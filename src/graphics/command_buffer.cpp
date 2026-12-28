#include <utility>

#include "command_buffer.hpp"

namespace nori::graphics
{
void binding_recorder::clear()
{
    bindings_.clear();
    recorded_.reset();
}

void binding_recorder::set(std::uint32_t index, binding_command binding)
{
    if (index >= bindings_.size())
    {
        bindings_.resize(static_cast<std::size_t>(index) + 1);
    }
    bindings_[index] = std::move(binding);
    recorded_.reset();
}

bool binding_recorder::is_dirty() const
{
    return !recorded_;
}

binding_range binding_recorder::record(std::vector<binding_command>& destination)
{
    if (!recorded_)
    {
        recorded_ = binding_range{destination.size(), bindings_.size()};
        destination.append_range(bindings_);
    }
    return *recorded_;
}

render_pass_targets::render_pass_targets(const render_pass_desc& desc) :
    colors_{desc.render_targets.begin(), desc.render_targets.end()},
    depth_stencil_{desc.depth_stencil}
{
}

render_pass_desc render_pass_targets::desc() const
{
    return render_pass_desc{colors_, depth_stencil_};
}

bool render_pass_targets::contains(texture_handle target) const
{
    return std::ranges::contains(colors_, target, &render_target_desc::target) || (depth_stencil_ && depth_stencil_->target == target);
}

void command_buffer::clear()
{
    pass = {};
    states.clear();
    bindings.clear();
    constants.clear();
    edges.clear();
    draws.clear();
}

void compute_command_buffer::clear()
{
    pass = {};
    bindings.clear();
    constants.clear();
    dispatches.clear();
}

constants_command append_constants(std::vector<std::byte>& constants, std::span<const std::byte> data)
{
    const std::size_t offset{constants.size()};
    constants.append_range(data);
    return constants_command{offset, data.size()};
}
} // namespace nori::graphics
