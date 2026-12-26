#pragma once
#include <imgui.h>

#include <nori/graphics/render_pass.hpp>
#include <nori/graphics/texture.hpp>

namespace nori::graphics::imgui
{
void shutdown();

bool begin_render_pass(const render_pass_desc& desc);
void end_render_pass();

ImTextureID texture_id(texture_handle handle);
} // namespace nori::graphics::imgui
