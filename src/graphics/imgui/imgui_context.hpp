#pragma once
#include <memory>

#include <Windows.h>

#include <nori/graphics/texture.hpp>
#include <nori/math/vector.hpp>

struct ID3D12GraphicsCommandList;
struct ID3D12Device;
struct ID3D12CommandQueue;

namespace nori::graphics
{
class descriptor_allocator;
} // namespace nori::graphics

namespace nori::graphics::imgui
{
inline constexpr texture_format color_format{texture_format::rgba8_unorm};
inline constexpr texture_format depth_format{texture_format::d32_float};

class context
{
public:
    struct params
    {
        HWND hwnd;
        ID3D12Device* device;
        ID3D12CommandQueue* queue;
        descriptor_allocator* descriptors;
    };

    ~context();

    context(const context&) = delete;
    context(context&&) = delete;
    context& operator=(const context&) = delete;
    context& operator=(context&&) = delete;

    static std::unique_ptr<context> create(params args);

    bool process_window_message(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param);

    void begin_frame(math::vec2 render_target_size);
    void end_frame(ID3D12GraphicsCommandList* command_list);

    void render_platform_windows();

private:
    context();

    math::vec2 render_target_size_;
    bool has_pending_platform_windows_;
};
} // namespace nori::graphics::imgui
