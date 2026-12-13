#include <cassert>
#include <utility>

#include "command_encoder_internal.hpp"
#include "command_manager.hpp"

namespace nori::graphics
{
command_manager::command_manager() = default;

command_manager::~command_manager() = default;

render_pass_handle command_manager::begin_render_pass(const render_pass_desc& desc)
{
    const std::lock_guard lock{mutex_};
    return passes_.emplace(render_pass{
        {desc.render_targets.begin(), desc.render_targets.end()},
        desc.depth_stencil,
        {},
        0
    });
}

command_encoder* command_manager::begin_encode(render_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    if (!passes_.contains(handle))
    {
        return nullptr;
    }

    command_encoder* encoder{};
    if (available_encoders_.empty())
    {
        std::unique_ptr<command_encoder> object{new command_encoder};
        encoder = object.get();
        encoder_pool_.push_back(std::move(object));
    }
    else
    {
        encoder = available_encoders_.top();
        available_encoders_.pop();
    }

    command_buffer* buffer{};
    if (available_buffers_.empty())
    {
        auto object{std::make_unique<command_buffer>()};
        buffer = object.get();
        buffer_pool_.push_back(std::move(object));
    }
    else
    {
        buffer = available_buffers_.top();
        available_buffers_.pop();
    }
    buffer->pass = handle;
    encoder->impl_->begin_encode(buffer);
    ++passes_[handle].active_encoders;
    return encoder;
}

void command_manager::end_encode(command_encoder* encoder)
{
    assert(encoder);
    const std::lock_guard lock{mutex_};

    command_buffer* const buffer{encoder->impl_->end_encode()};
    render_pass& pass{passes_[buffer->pass]};
    pass.buffers.push_back(buffer);
    --pass.active_encoders;
    used_buffers_.push_back(buffer);
    available_encoders_.push(encoder);
}

std::optional<command_manager::render_pass> command_manager::end_render_pass(render_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    if (!passes_.contains(handle))
    {
        return std::nullopt;
    }
    render_pass& pass{passes_[handle]};
    if (pass.active_encoders != 0)
    {
        return std::nullopt;
    }
    render_pass recorded{std::move(pass)};
    passes_.erase(handle);
    return recorded;
}

bool command_manager::end_frame()
{
    const std::lock_guard lock{mutex_};
    if (encoder_pool_.size() != available_encoders_.size())
    {
        return false;
    }

    passes_.clear();
    for (const auto buffer : used_buffers_)
    {
        buffer->pass = {};
        buffer->states.clear();
        buffer->bindings.clear();
        buffer->constants.clear();
        buffer->draws.clear();
        available_buffers_.push(buffer);
    }
    used_buffers_.clear();
    return true;
}
} // namespace nori::graphics
