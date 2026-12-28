#include <cassert>
#include <utility>

#include <Windows.h>

#include <backends/imgui_impl_dx12.h>
#include <backends/imgui_impl_win32.h>
#include <imgui.h>

#include "config.hpp"
#include "descriptor_allocator.hpp"
#include "format.hpp"
#include "imgui_context.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param);

namespace nori::graphics::imgui
{
context::~context()
{
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

std::unique_ptr<context> context::create(params args)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    if (!ImGui_ImplWin32_Init(args.hwnd))
    {
        ImGui::DestroyContext();
        return nullptr;
    }

    ImGui_ImplDX12_InitInfo init_info;
    init_info.Device = args.device;
    init_info.CommandQueue = args.queue;
    init_info.NumFramesInFlight = graphics::frames_in_flight;
    init_info.RTVFormat = to_dxgi_format(color_format);
    init_info.DSVFormat = to_dxgi_format(depth_format);
    init_info.UserData = args.descriptors;
    init_info.SrvDescriptorHeap = args.descriptors->heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    init_info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu)
    {
        descriptor_allocator* const allocator{static_cast<descriptor_allocator*>(info->UserData)};
        const descriptor_handle handle{allocator->allocate(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV).release()};
        assert(handle.cpu.ptr != 0);
        *cpu = handle.cpu;
        *gpu = handle.gpu;
    };
    init_info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE)
    {
        descriptor_allocator* const allocator{static_cast<descriptor_allocator*>(info->UserData)};
        allocator->free(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, cpu);
    };
    if (!ImGui_ImplDX12_Init(&init_info))
    {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return nullptr;
    }

    std::unique_ptr<context> ctx{new context};
    if (!ImGui_ImplDX12_CreateDeviceObjects())
    {
        return nullptr;
    }
    return ctx;
}

bool context::process_window_message(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param)
{
    return ImGui_ImplWin32_WndProcHandler(hwnd, message, w_param, l_param) != 0;
}

void context::begin_frame(math::vec2 render_target_size)
{
    render_target_size_ = render_target_size;
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void context::end_frame(ID3D12GraphicsCommandList* command_list)
{
    ImGui::Render();
    ImDrawData* const data{ImGui::GetDrawData()};
    const ImVec2 scale{data->FramebufferScale};
    if (data->DisplaySize.x > 0.0f && data->DisplaySize.y > 0.0f)
    {
        data->FramebufferScale = ImVec2{
            render_target_size_.x / data->DisplaySize.x,
            render_target_size_.y / data->DisplaySize.y
        };
    }
    ImGui_ImplDX12_RenderDrawData(data, command_list);
    data->FramebufferScale = scale;
    has_pending_platform_windows_ = true;
}

void context::render_platform_windows()
{
    if (!std::exchange(has_pending_platform_windows_, false))
    {
        return;
    }
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
}

context::context() :
    render_target_size_{},
    has_pending_platform_windows_{false}
{
}
} // namespace nori::graphics::imgui
