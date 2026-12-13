add_library(nori STATIC)
add_library(nori::nori ALIAS nori)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/core.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/abort.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/delegate.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/encoding.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/endian.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/hash.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/multicast_delegate.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/rtti.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/slot_map.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/timer.hpp
    PRIVATE
        core/abort.cpp
        core/encoding.cpp
        core/timer.cpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/ecs.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/command_buffer.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/component_hook.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/component_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/component_type.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/entity_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/singleton_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/type_id.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/entity.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/system.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/view.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/world.hpp
    PRIVATE
        ecs/command_buffer.cpp
        ecs/component_manager.cpp
        ecs/entity_manager.cpp
        ecs/system_scheduler.cpp
        ecs/type_id.cpp
        ecs/world.cpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/math.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/basic_vector.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/bvh.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/geometry.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/hash_grid.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/integer_vector.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/intersection.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/matrix.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/quaternion.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/transform.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/vector.hpp
    PRIVATE
        math/geometry.cpp
        math/intersection.cpp
        math/matrix.cpp
        math/quaternion.cpp
        math/transform.cpp
        math/vector.cpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/resource.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/binary.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/error_code.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/image.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/model.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/operations.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/path.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/value.hpp
    PRIVATE
        resource/codec/data_pool.cpp
        resource/codec/data_pool.hpp
        resource/codec/format.hpp
        resource/codec/name_table.cpp
        resource/codec/name_table.hpp
        resource/codec/property_table.cpp
        resource/codec/property_table.hpp
        resource/codec/writer.cpp
        resource/codec/writer.hpp
        resource/context.cpp
        resource/context.hpp
        resource/file_registry.cpp
        resource/file_registry.hpp
        resource/hierarchy.cpp
        resource/hierarchy.hpp
        resource/loader.cpp
        resource/loader.hpp
        resource/model.cpp
        resource/model.hpp
        resource/operations.cpp
        resource/path.cpp
        resource/property.cpp
        resource/property.hpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/asset.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/asset/cook.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/asset/error_code.hpp
    PRIVATE
        ${lodepng_SOURCE_DIR}/lodepng.cpp
        ${ufbx_SOURCE_DIR}/ufbx.c
        asset/binary_cook.cpp
        asset/file_io.cpp
        asset/file_io.hpp
        asset/image_cook.cpp
        asset/image_decode.cpp
        asset/image_decode.hpp
        asset/model_cook.cpp
        asset/shader_cook.cpp
)

if(WIN32)
    set(shader_source_dir "${CMAKE_CURRENT_SOURCE_DIR}/graphics/shader")
    set(shader_deps
        ${shader_source_dir}/blit.hlsli
        ${shader_source_dir}/line.hlsli
        ${shader_source_dir}/rect.hlsli
    )
    include(${PROJECT_SOURCE_DIR}/cmake/shaders.cmake)

    target_sources(nori
        PRIVATE
            FILE_SET shaders TYPE nori_hlsl
            FILES
                ${shader_source_dir}/blit.ps.hlsl
                ${shader_source_dir}/blit.vs.hlsl
                ${shader_source_dir}/line.ps.hlsl
                ${shader_source_dir}/line.vs.hlsl
                ${shader_source_dir}/rect.ps.hlsl
                ${shader_source_dir}/rect.vs.hlsl
                ${shader_source_dir}/text.ps.hlsl
                ${shader_source_dir}/text.vs.hlsl
        PUBLIC
            FILE_SET HEADERS
            BASE_DIRS ${PROJECT_SOURCE_DIR}/include
            FILES
                ${PROJECT_SOURCE_DIR}/include/nori/core/win32.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/buffer.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/command_encoder.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/error_code.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/line.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/operations.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/pipeline.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/rect.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/render_pass.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/sampler.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/swap_chain.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/text.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/texture.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/transfer.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/win32.hpp
        PRIVATE
            graphics/command_buffer.hpp
            graphics/command_encoder.cpp
            graphics/command_encoder_internal.hpp
            graphics/command_manager.cpp
            graphics/command_manager.hpp
            graphics/command_queue.cpp
            graphics/command_queue.hpp
            graphics/config.hpp
            graphics/context.cpp
            graphics/context.hpp
            graphics/context_frame.cpp
            graphics/context_resource.cpp
            graphics/context_text.cpp
            graphics/descriptor_allocator.cpp
            graphics/descriptor_allocator.hpp
            graphics/format.cpp
            graphics/format.hpp
            graphics/operations.cpp
            graphics/rendering/renderer.cpp
            graphics/rendering/renderer.hpp
            graphics/rendering/renderer_draw.cpp
            graphics/rendering/renderer_shape.cpp
            graphics/rendering/renderer_target.cpp
            graphics/resource/buffer_manager.cpp
            graphics/resource/buffer_manager.hpp
            graphics/resource/pipeline_manager.cpp
            graphics/resource/pipeline_manager.hpp
            graphics/resource/render_target_info.hpp
            graphics/resource/render_target_signature.hpp
            graphics/resource/sampler_manager.cpp
            graphics/resource/sampler_manager.hpp
            graphics/resource/swap_chain.cpp
            graphics/resource/swap_chain.hpp
            graphics/resource/swap_chain_manager.cpp
            graphics/resource/swap_chain_manager.hpp
            graphics/resource/texture_manager.cpp
            graphics/resource/texture_manager.hpp
            graphics/resource_states.cpp
            graphics/resource_states.hpp
            graphics/text/font_registry.cpp
            graphics/text/font_registry.hpp
            graphics/text/glyph_atlas.cpp
            graphics/text/glyph_atlas.hpp
            graphics/text/glyph_rasterizer.cpp
            graphics/text/glyph_rasterizer.hpp
            graphics/text/layout.cpp
            graphics/text/layout.hpp
            graphics/text/layout_objects.cpp
            graphics/text/layout_objects.hpp
            graphics/text/manager.cpp
            graphics/text/manager.hpp
            graphics/text/page_refs.cpp
            graphics/text/page_refs.hpp
            graphics/text/pipeline_cache.cpp
            graphics/text/pipeline_cache.hpp
            graphics/transfer/manager.cpp
            graphics/transfer/manager.hpp
            graphics/upload_manager.cpp
            graphics/upload_manager.hpp
            ${shader_deps}
    )

    set_source_files_properties(${shader_deps} PROPERTIES HEADER_FILE_ONLY TRUE)
    set_source_files_properties(${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
        PROPERTIES SKIP_LINTING ON
    )
endif()

if(NORI_ENABLE_IMGUI)
    set(nori_imgui_definitions
        IMGUI_DEFINE_MATH_OPERATORS
        IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    )
    add_subdirectory(graphics/imgui)
    target_sources(nori
        PRIVATE
            graphics/imgui/imgui_accessor.cpp
            graphics/imgui/imgui_context.cpp
            graphics/imgui/imgui_context.hpp
            $<TARGET_OBJECTS:nori_imgui_objects>
    )
endif()

target_include_directories(nori SYSTEM PRIVATE
    "${lodepng_SOURCE_DIR}"
    "${ufbx_SOURCE_DIR}"
    "${nori_dxc_include_dir}"
)
if(WIN32)
    target_include_directories(nori PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>
        ${CMAKE_CURRENT_SOURCE_DIR}/graphics
    )
endif()
if(NORI_ENABLE_IMGUI)
    target_include_directories(nori SYSTEM PRIVATE ${imgui_SOURCE_DIR})
endif()

nori_configure_target(nori)
target_compile_definitions(nori PRIVATE
    LODEPNG_NO_COMPILE_ANCILLARY_CHUNKS
    LODEPNG_NO_COMPILE_DISK
    LODEPNG_NO_COMPILE_ENCODER
)
if(WIN32)
    target_compile_definitions(nori PRIVATE USING_DIRECTX_HEADERS)
endif()
if(NORI_ENABLE_IMGUI)
    target_compile_definitions(nori PRIVATE NORI_ENABLE_IMGUI ${nori_imgui_definitions})
endif()

target_link_libraries(nori PRIVATE
    Threads::Threads
    ${CMAKE_DL_LIBS}
    "$<BUILD_LOCAL_INTERFACE:nori::directxtex>$<INSTALL_INTERFACE:nori::asset_directxtex>"
)
if(WIN32)
    target_link_libraries(nori PRIVATE
        "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectX-Headers>"
        "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectX-Guids>$<INSTALL_INTERFACE:nori::directx_guids>"
        d3d12 dxgi dwrite d2d1 gdi32 ole32
    )
endif()
if(NORI_ENABLE_IMGUI)
    target_link_libraries(nori PRIVATE d3dcompiler dwmapi)
endif()

if(NORI_INSTALL)
    install(FILES $<TARGET_FILE:DirectXTex>
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
        COMPONENT sdk
    )
    if(WIN32)
        install(FILES $<TARGET_FILE:Microsoft::DirectX-Guids>
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
            COMPONENT sdk
        )
        install(FILES "${nori_dxc_library}"
            DESTINATION ${CMAKE_INSTALL_BINDIR}
            COMPONENT sdk
        )
    else()
        install(FILES $<TARGET_FILE:Microsoft::DirectX-Headers>
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
            COMPONENT sdk
        )
        install(FILES "${nori_dxc_library}"
            DESTINATION ${CMAKE_INSTALL_LIBDIR}
            COMPONENT sdk
        )
    endif()
endif()
