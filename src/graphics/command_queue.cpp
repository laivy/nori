#include <cassert>
#include <limits>
#include <utility>

#include <Windows.h>

#include <nori/core/abort.hpp>

#include "command_queue.hpp"

namespace nori::graphics
{
command_queue::~command_queue()
{
    discard();
    if (has_pending_work_ && !wait_idle() && !is_device_removed())
    {
        core::abort("gpu shutdown synchronization failed");
    }
    collect();
    ::CloseHandle(event_);
}

std::unique_ptr<command_queue> command_queue::create(ID3D12Device* device)
{
    constexpr D3D12_COMMAND_QUEUE_DESC desc{};
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence;
    if (FAILED(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue))) ||
        FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence))))
    {
        return nullptr;
    }
    void* const event{::CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    if (!event)
    {
        return nullptr;
    }
    return std::unique_ptr<command_queue>{new command_queue{device, std::move(queue), std::move(fence), event}};
}

bool command_queue::begin_frame()
{
    assert(!is_frame_active_);
    if (recording_ && !submit())
    {
        return false;
    }

    const std::uint64_t fence{frame_fences_.at(frame_index_)};
    if (fence != 0 && !wait(fence))
    {
        return false;
    }
    if (!record())
    {
        return false;
    }
    is_frame_active_ = true;
    return true;
}

result<void> command_queue::execute()
{
    assert(is_frame_active_);
    const result<void> res{execute_recording()};
    if (!res)
    {
        is_frame_active_ = false;
    }
    return res;
}

result<std::uint64_t> command_queue::end_frame()
{
    assert(is_frame_active_);
    is_frame_active_ = false;
    if (submission_error_)
    {
        return std::unexpected{*submission_error_};
    }
    const result<std::uint64_t> res{signal()};
    if (!res)
    {
        return res;
    }

    frame_fences_.at(frame_index_) = *res;
    frame_index_ = (frame_index_ + 1) % frames_in_flight;
    for (auto& resource : frame_releases_)
    {
        deferred_releases_.push_back({*res, std::move(resource)});
    }
    frame_releases_.clear();
    return res;
}

ID3D12GraphicsCommandList* command_queue::record()
{
    if (!is_usable())
    {
        return nullptr;
    }
    if (!recording_)
    {
        collect();
        command_context ctx{};
        if (pool_.empty())
        {
            if (FAILED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&ctx.allocator))) ||
                FAILED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, ctx.allocator.Get(), nullptr, IID_PPV_ARGS(&ctx.list))))
            {
                return nullptr;
            }
        }
        else
        {
            ctx = std::move(pool_.top());
            pool_.pop();
            if (FAILED(ctx.allocator->Reset()) || FAILED(ctx.list->Reset(ctx.allocator.Get(), nullptr)))
            {
                return nullptr;
            }
        }
        ctx.completion = std::make_shared<command_submission>(0, false);
        recording_ = std::move(ctx);
    }
    return recording_->list.Get();
}

void command_queue::retain(IUnknown* resource)
{
    assert(recording_);
    recording_->resources.emplace_back(resource);
}

void command_queue::on_completed(std::move_only_function<void()> callback)
{
    assert(recording_);
    if (callback)
    {
        recording_->callbacks.push_back(std::move(callback));
    }
}

result<std::uint64_t> command_queue::submit()
{
    if (is_frame_active_)
    {
        return std::unexpected{error_code::frame_active};
    }
    if (const result<void> res{execute_recording()}; !res)
    {
        return std::unexpected{res.error()};
    }
    return signal();
}

void command_queue::discard()
{
    if (recording_)
    {
        recording_->completion->failed = true;
        recording_.reset();
    }
}

void command_queue::collect()
{
    const std::uint64_t completed{completed_fence_value()};
    if (completed == std::numeric_limits<std::uint64_t>::max())
    {
        return;
    }
    std::erase_if(pending_, [this, completed](command_context& ctx)
    {
        if (!ctx.completion->fence_value || ctx.completion->fence_value > completed)
        {
            return false;
        }
        for (auto& callback : ctx.callbacks)
        {
            callback();
        }
        ctx.resources.clear();
        ctx.callbacks.clear();
        ctx.completion.reset();
        pool_.push(std::move(ctx));
        return true;
    });
    std::erase_if(deferred_releases_, [completed](const deferred_release& item)
    {
        return item.fence_value && item.fence_value <= completed;
    });
}

bool command_queue::poll(std::uint64_t value)
{
    const std::uint64_t completed{completed_fence_value()};
    if (completed == std::numeric_limits<std::uint64_t>::max())
    {
        return false;
    }
    collect();
    return value <= completed;
}

bool command_queue::wait(std::uint64_t value)
{
    const std::uint64_t completed{completed_fence_value()};
    if (completed == std::numeric_limits<std::uint64_t>::max())
    {
        return false;
    }
    if (value <= completed)
    {
        return true;
    }
    if (FAILED(fence_->SetEventOnCompletion(value, event_)))
    {
        return false;
    }
    return ::WaitForSingleObject(event_, INFINITE) == WAIT_OBJECT_0 &&
        completed_fence_value() != std::numeric_limits<std::uint64_t>::max();
}

bool command_queue::wait_idle()
{
    const result<std::uint64_t> res{signal()};
    if (!res || !wait(*res))
    {
        return false;
    }
    has_pending_work_ = false;
    return true;
}

ID3D12GraphicsCommandList* command_queue::recording_list() const
{
    assert(recording_);
    return recording_->list.Get();
}

std::shared_ptr<command_submission> command_queue::submission() const
{
    assert(recording_);
    return recording_->completion;
}

std::uint32_t command_queue::frame_index() const
{
    return frame_index_;
}

bool command_queue::is_frame_active() const
{
    return is_frame_active_;
}

bool command_queue::is_usable() const
{
    return !submission_error_;
}

bool command_queue::is_device_removed() const
{
    return FAILED(device_->GetDeviceRemovedReason());
}

std::uint64_t command_queue::completed_fence_value() const
{
    return fence_->GetCompletedValue();
}

ID3D12CommandQueue* command_queue::native() const
{
    return queue_.Get();
}

command_queue::resource_holder_base::~resource_holder_base() = default;

command_queue::command_queue(ID3D12Device* device, Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue, Microsoft::WRL::ComPtr<ID3D12Fence> fence, void* event) :
    device_{device},
    queue_{std::move(queue)},
    fence_{std::move(fence)},
    event_{event},
    next_fence_value_{1},
    has_pending_work_{false},
    submission_error_{},
    is_frame_active_{false},
    frame_index_{0},
    frame_fences_{}
{
}

result<void> command_queue::execute_recording()
{
    if (submission_error_)
    {
        return std::unexpected{*submission_error_};
    }

    if (!recording_)
    {
        return {};
    }
    if (FAILED(recording_->list->Close()))
    {
        submission_error_ = error_code::command_failed;
        discard();
        return std::unexpected{*submission_error_};
    }

    assert(pending_.empty() || pending_.back().completion->fence_value != 0);
    const command_context& ctx{pending_.emplace_back(std::move(*recording_))};
    recording_.reset();
    ID3D12CommandList* const list{ctx.list.Get()};
    queue_->ExecuteCommandLists(1, &list);
    has_pending_work_ = true;
    return {};
}

result<std::uint64_t> command_queue::signal()
{
    const std::uint64_t value{next_fence_value_};
    const bool signaled{SUCCEEDED(queue_->Signal(fence_.Get(), value)) && completed_fence_value() != std::numeric_limits<std::uint64_t>::max()};
    command_submission* const completion{pending_.empty() ? nullptr : pending_.back().completion.get()};
    if (completion && !completion->fence_value && !completion->failed)
    {
        completion->fence_value = signaled ? value : 0;
        completion->failed = !signaled;
    }
    if (!signaled)
    {
        submission_error_ = error_code::synchronization_failed;
        return std::unexpected{*submission_error_};
    }

    ++next_fence_value_;
    has_pending_work_ = true;
    if (!recording_)
    {
        for (auto& item : deferred_releases_)
        {
            if (!item.fence_value)
            {
                item.fence_value = value;
            }
        }
    }
    return value;
}

void command_queue::enqueue(std::unique_ptr<resource_holder_base> resource)
{
    if (is_frame_active_)
    {
        frame_releases_.push_back(std::move(resource));
    }
    else
    {
        deferred_releases_.push_back({0, std::move(resource)});
    }
}
} // namespace nori::graphics
