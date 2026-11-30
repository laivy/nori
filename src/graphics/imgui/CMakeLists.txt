set(nori_imgui_definitions
    IMGUI_DEFINE_MATH_OPERATORS
    IMGUI_DISABLE_OBSOLETE_FUNCTIONS
)

add_library(nori_imgui_objects OBJECT)
target_sources(nori_imgui_objects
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
target_include_directories(nori_imgui_objects PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)
target_include_directories(nori_imgui_objects SYSTEM PRIVATE ${imgui_SOURCE_DIR})
target_compile_features(nori_imgui_objects PRIVATE $<TARGET_PROPERTY:nori,INTERFACE_COMPILE_FEATURES>)
target_compile_options(nori_imgui_objects PRIVATE
    $<TARGET_PROPERTY:nori,INTERFACE_COMPILE_OPTIONS>
    $<$<CXX_COMPILER_ID:MSVC>:/W0>
    $<$<CXX_COMPILER_ID:GNU,Clang>:-w>
)
target_compile_definitions(nori_imgui_objects PRIVATE
    $<TARGET_PROPERTY:nori,INTERFACE_COMPILE_DEFINITIONS>
    ${nori_imgui_definitions}
    USING_DIRECTX_HEADERS
)
target_link_libraries(nori_imgui_objects PRIVATE
    nori_compile_options
    Microsoft::DirectX-Headers
)
set_target_properties(nori_imgui_objects PROPERTIES
    COMPILE_WARNING_AS_ERROR OFF
    CXX_EXTENSIONS OFF
)

add_library(nori_imgui INTERFACE)
add_library(nori::graphics::imgui ALIAS nori_imgui)
target_sources(nori_imgui
    INTERFACE
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES ${PROJECT_SOURCE_DIR}/include/nori/graphics/imgui.hpp
    INTERFACE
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
)
target_include_directories(nori_imgui SYSTEM INTERFACE
    $<BUILD_INTERFACE:${imgui_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/imgui>
)
target_compile_definitions(nori_imgui INTERFACE ${nori_imgui_definitions})
target_link_libraries(nori_imgui INTERFACE nori::nori)
set_target_properties(nori_imgui PROPERTIES EXPORT_NAME graphics::imgui)
