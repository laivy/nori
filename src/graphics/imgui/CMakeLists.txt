add_library(nori_imgui STATIC)
add_library(nori::graphics::imgui ALIAS nori_imgui)

target_sources(nori_imgui
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES ${PROJECT_SOURCE_DIR}/include/nori/graphics/imgui.hpp
    PUBLIC
        FILE_SET imgui_headers TYPE HEADERS
        BASE_DIRS ${imgui_SOURCE_DIR}
        FILES
            ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.h
            ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.h
            ${imgui_SOURCE_DIR}/imconfig.h
            ${imgui_SOURCE_DIR}/imgui.h
            ${imgui_SOURCE_DIR}/imgui_internal.h
            ${imgui_SOURCE_DIR}/imstb_rectpack.h
            ${imgui_SOURCE_DIR}/imstb_textedit.h
            ${imgui_SOURCE_DIR}/imstb_truetype.h
            ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.h
    PRIVATE
        imgui_accessor.cpp
        imgui_context.cpp
        imgui_context.hpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)
target_include_directories(nori_imgui SYSTEM PUBLIC
    $<BUILD_INTERFACE:${imgui_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/imgui>
)

target_include_directories(nori_imgui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

nori_configure_target(nori_imgui NO_WARNINGS)
target_compile_definitions(nori_imgui PUBLIC
    IMGUI_DEFINE_MATH_OPERATORS
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
)
target_compile_definitions(nori_imgui PRIVATE USING_DIRECTX_HEADERS)
target_link_libraries(nori_imgui
    PUBLIC nori::nori
    PRIVATE "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectX-Headers>" d3d12 dxgi d3dcompiler dwmapi
)
set_target_properties(nori_imgui PROPERTIES EXPORT_NAME graphics::imgui)
