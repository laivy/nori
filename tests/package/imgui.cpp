#include <nori/graphics/imgui.hpp>

int main()
{
    nori::graphics::imgui::shutdown();
    return ImGui::GetCurrentContext() ? 1 : 0;
}
