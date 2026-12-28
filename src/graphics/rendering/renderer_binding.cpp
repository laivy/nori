#include <concepts>
#include <utility>

#include "rendering/renderer.hpp"
#include "resource/buffer_manager.hpp"
#include "resource/sampler_manager.hpp"
#include "resource/texture_manager.hpp"
#include "resource_states.hpp"

namespace
{
bool is_matching_binding(nori::graphics::shader_binding_type type, const nori::graphics::binding_command& binding)
{
    switch (type)
    {
    case nori::graphics::shader_binding_type::constant_buffer:
    {
        return std::holds_alternative<nori::graphics::constant_buffer_command>(binding) ||
            std::holds_alternative<nori::graphics::constants_command>(binding);
    }
    case nori::graphics::shader_binding_type::buffer_srv:
    case nori::graphics::shader_binding_type::buffer_uav:
    {
        return std::holds_alternative<nori::graphics::buffer_handle>(binding);
    }
    case nori::graphics::shader_binding_type::texture_srv:
    case nori::graphics::shader_binding_type::texture_uav:
    {
        return std::holds_alternative<nori::graphics::texture_handle>(binding);
    }
    case nori::graphics::shader_binding_type::sampler:
    {
        return std::holds_alternative<nori::graphics::sampler_handle>(binding);
    }
    default:
        std::unreachable();
    }
}

void set_root_binding(ID3D12GraphicsCommandList* command_list, std::uint32_t slot, const nori::graphics::shader_binding& slot_desc, D3D12_GPU_VIRTUAL_ADDRESS address, D3D12_GPU_DESCRIPTOR_HANDLE descriptor)
{
    if (slot_desc.visibility == nori::graphics::shader_stage::compute)
    {
        if (slot_desc.type == nori::graphics::shader_binding_type::constant_buffer)
        {
            command_list->SetComputeRootConstantBufferView(slot, address);
        }
        else
        {
            command_list->SetComputeRootDescriptorTable(slot, descriptor);
        }
    }
    else if (slot_desc.type == nori::graphics::shader_binding_type::constant_buffer)
    {
        command_list->SetGraphicsRootConstantBufferView(slot, address);
    }
    else
    {
        command_list->SetGraphicsRootDescriptorTable(slot, descriptor);
    }
}
} // namespace

namespace nori::graphics::rendering
{
void renderer::reset_bindings(std::vector<binding_state>& bindings, std::span<const binding_command> commands)
{
    bindings.clear();
    bindings.reserve(commands.size());
    for (const auto& command : commands)
    {
        bindings.push_back({.command = &command, .dirty = true});
    }
}

bool renderer::resolve_binding(const shader_binding& slot_desc, binding_state& binding, std::span<const std::byte> constants)
{
    return std::visit([&]<typename T>(const T& value) -> bool
    {
        if constexpr (std::same_as<T, constants_command>)
        {
            const result<frame_upload_buffer_view> view{buffers_->create_frame_upload_buffer(buffer_usage::constant, constants.subspan(value.offset, value.size))};
            if (!view)
            {
                return false;
            }
            binding.address = buffers_->at(view->buffer).resource->GetGPUVirtualAddress() + view->offset;
            return true;
        }
        else if constexpr (std::same_as<T, constant_buffer_command>)
        {
            resource::buffer& buffer{buffers_->at(value.buffer)};
            buffer.transition(command_list(), D3D12_RESOURCE_STATE_GENERIC_READ);
            binding.address = buffer.resource->GetGPUVirtualAddress() + value.offset;
            return true;
        }
        else if constexpr (std::same_as<T, buffer_handle>)
        {
            resource::buffer& buffer{buffers_->at(value)};
            const bool is_uav{slot_desc.type == shader_binding_type::buffer_uav};
            const unique_descriptor_handle& view{is_uav ? buffer.uav_handle : buffer.srv_handle};
            if (!view)
            {
                return false;
            }
            buffer.transition(command_list(), is_uav ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : D3D12_RESOURCE_STATE_GENERIC_READ);
            binding.descriptor = view.get().gpu;
            return true;
        }
        else if constexpr (std::same_as<T, texture_handle>)
        {
            resource::texture& texture{textures_->at(value)};
            if (slot_desc.type == shader_binding_type::texture_uav)
            {
                if (!texture.uav_handle)
                {
                    return false;
                }
                texture.states.transition(command_list(), texture.resource.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, 0);
                binding.descriptor = texture.uav_handle.get().gpu;
                return true;
            }
            if (!texture.srv_handle)
            {
                return false;
            }
            const resource::texture_srv view{texture.srv(binding.mip_level)};
            texture.states.transition(command_list(), texture.resource.Get(), D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, view.subresource);
            binding.descriptor = view.descriptor;
            return true;
        }
        else if constexpr (std::same_as<T, sampler_handle>)
        {
            binding.descriptor = samplers_->descriptor(value);
            return true;
        }
        else
        {
            std::unreachable();
        }
    }, *binding.command);
}

bool renderer::bind_resources(std::span<const shader_binding> layout, std::span<binding_state> bindings, std::span<const std::byte> constants)
{
    if (bindings.size() < layout.size())
    {
        return false;
    }
    for (std::size_t slot{0}; slot < layout.size(); ++slot)
    {
        if (!is_matching_binding(layout[slot].type, *bindings[slot].command))
        {
            return false;
        }
    }

    for (std::uint32_t slot{0}; slot < layout.size(); ++slot)
    {
        binding_state& binding{bindings[slot]};
        const shader_binding& slot_desc{layout[slot]};
        if (binding.dirty || slot_desc.type == shader_binding_type::buffer_uav || slot_desc.type == shader_binding_type::texture_uav)
        {
            if (!resolve_binding(slot_desc, binding, constants))
            {
                return false;
            }
            binding.dirty = false;
        }
        set_root_binding(command_list(), slot, slot_desc, binding.address, binding.descriptor);
    }
    return true;
}
} // namespace nori::graphics::rendering
