#pragma once
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <stack>
#include <vector>

#include <nori/core/slot_map.hpp>
#include <nori/graphics/compute_pass.hpp>
#include <nori/graphics/render_pass.hpp>

#include "command_buffer.hpp"

namespace nori::graphics
{
class compute_encoder;
class render_encoder;

class command_manager
{
public:
    struct render_pass
    {
        std::vector<render_target_desc> render_targets;
        std::optional<depth_stencil_desc> depth_stencil;
        std::vector<const command_buffer*> buffers;
        std::size_t active_encoders;
    };

    struct compute_pass
    {
        std::vector<const compute_command_buffer*> buffers;
        std::size_t active_encoders;
    };

    command_manager();
    ~command_manager();

    command_manager(const command_manager&) = delete;
    command_manager(command_manager&&) = delete;
    command_manager& operator=(const command_manager&) = delete;
    command_manager& operator=(command_manager&&) = delete;

    render_pass_handle begin_render_pass(const render_pass_desc& desc);
    std::optional<render_pass> end_render_pass(render_pass_handle handle);
    render_encoder* begin_encode(render_pass_handle handle);
    void end_encode(render_encoder* encoder);

    compute_pass_handle begin_compute_pass();
    std::optional<compute_pass> end_compute_pass(compute_pass_handle handle);
    compute_encoder* begin_encode(compute_pass_handle handle);
    void end_encode(compute_encoder* encoder);

    bool end_frame();

private:
    template <typename Handle, typename Pass, typename Encoder, typename Buffer>
    class pass_pool
    {
    public:
        pass_pool();

        Handle begin_pass(Pass pass);
        std::optional<Pass> end_pass(Handle handle);
        Encoder* begin_encode(Handle handle);
        void end_encode(Encoder* encoder);

        bool has_active_encoders() const;
        void clear();

    private:
        core::slot_map<Handle, Pass> passes_;
        std::vector<std::unique_ptr<Buffer>> buffers_;
        std::size_t used_buffers_;
        std::vector<std::unique_ptr<Encoder>> encoders_;
        std::stack<Encoder*, std::vector<Encoder*>> available_encoders_;
    };

    std::mutex mutex_;
    pass_pool<render_pass_handle, render_pass, render_encoder, command_buffer> render_passes_;
    pass_pool<compute_pass_handle, compute_pass, compute_encoder, compute_command_buffer> compute_passes_;
};
} // namespace nori::graphics
