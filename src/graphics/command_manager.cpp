#include <cassert>
#include <utility>

#include "command_manager.hpp"
#include "compute_encoder_internal.hpp"
#include "render_encoder_internal.hpp"

namespace nori::graphics
{
command_manager::command_manager() = default;

command_manager::~command_manager() = default;

render_pass_handle command_manager::begin_render_pass(const render_pass_desc& desc)
{
    const std::lock_guard lock{mutex_};
    return render_passes_.begin_pass(render_pass{
        {desc.render_targets.begin(), desc.render_targets.end()},
        desc.depth_stencil,
        {},
        0
    });
}

std::optional<command_manager::render_pass> command_manager::end_render_pass(render_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    return render_passes_.end_pass(handle);
}

render_encoder* command_manager::begin_encode(render_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    return render_passes_.begin_encode(handle);
}

void command_manager::end_encode(render_encoder* encoder)
{
    const std::lock_guard lock{mutex_};
    render_passes_.end_encode(encoder);
}

compute_pass_handle command_manager::begin_compute_pass()
{
    const std::lock_guard lock{mutex_};
    return compute_passes_.begin_pass({});
}

std::optional<command_manager::compute_pass> command_manager::end_compute_pass(compute_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    return compute_passes_.end_pass(handle);
}

compute_encoder* command_manager::begin_encode(compute_pass_handle handle)
{
    const std::lock_guard lock{mutex_};
    return compute_passes_.begin_encode(handle);
}

void command_manager::end_encode(compute_encoder* encoder)
{
    const std::lock_guard lock{mutex_};
    compute_passes_.end_encode(encoder);
}

bool command_manager::end_frame()
{
    const std::lock_guard lock{mutex_};
    if (render_passes_.has_active_encoders() || compute_passes_.has_active_encoders())
    {
        return false;
    }

    render_passes_.clear();
    compute_passes_.clear();
    return true;
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::pass_pool() :
    used_buffers_{0}
{
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
Handle command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::begin_pass(Pass pass)
{
    return passes_.emplace(std::move(pass));
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
std::optional<Pass> command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::end_pass(Handle handle)
{
    if (!passes_.contains(handle) || passes_[handle].active_encoders != 0)
    {
        return std::nullopt;
    }
    Pass recorded{std::move(passes_[handle])};
    passes_.erase(handle);
    return recorded;
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
Encoder* command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::begin_encode(Handle handle)
{
    if (!passes_.contains(handle))
    {
        return nullptr;
    }

    Encoder* encoder{};
    if (available_encoders_.empty())
    {
        std::unique_ptr<Encoder> object{new Encoder};
        encoder = object.get();
        encoders_.push_back(std::move(object));
    }
    else
    {
        encoder = available_encoders_.top();
        available_encoders_.pop();
    }

    if (used_buffers_ == buffers_.size())
    {
        buffers_.push_back(std::make_unique<Buffer>());
    }
    Buffer* const buffer{buffers_[used_buffers_++].get()};
    buffer->pass = handle;
    encoder->impl_->begin_encode(buffer);
    ++passes_[handle].active_encoders;
    return encoder;
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
void command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::end_encode(Encoder* encoder)
{
    assert(encoder);
    Buffer* const buffer{encoder->impl_->end_encode()};
    Pass& pass{passes_[buffer->pass]};
    pass.buffers.push_back(buffer);
    --pass.active_encoders;
    available_encoders_.push(encoder);
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
bool command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::has_active_encoders() const
{
    return encoders_.size() != available_encoders_.size();
}

template <typename Handle, typename Pass, typename Encoder, typename Buffer>
void command_manager::pass_pool<Handle, Pass, Encoder, Buffer>::clear()
{
    passes_.clear();
    while (used_buffers_ != 0)
    {
        buffers_[--used_buffers_]->clear();
    }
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
} // namespace nori::graphics
