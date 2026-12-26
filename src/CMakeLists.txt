add_library(nori STATIC)
add_library(nori::nori ALIAS nori)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/animation.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/animation/blending.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/animation/sampling.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/animation/skinning.hpp
    PRIVATE
        animation/blending.cpp
        animation/sampling.cpp
        animation/skinning.cpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/application.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/application/loop.hpp
    PRIVATE
        application/loop.cpp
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
        asset/audio_cook.cpp
        asset/binary_cook.cpp
        asset/cgltf.c
        asset/error.hpp
        asset/file_io.cpp
        asset/file_io.hpp
        asset/gltf_animation.cpp
        asset/gltf_common.hpp
        asset/gltf_material.cpp
        asset/gltf_mesh.cpp
        asset/image_cook.cpp
        asset/image_decode.cpp
        asset/image_decode.hpp
        asset/model_cook.cpp
        asset/shader_cook.cpp
        asset/stb_image.c
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/audio.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/bus.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/error_code.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/operations.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/sound.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/spatial.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/audio/voice.hpp
    PRIVATE
        audio/context.cpp
        audio/context.hpp
        audio/context_bus.cpp
        audio/context_spatial.cpp
        audio/context_voice.cpp
        audio/limits.hpp
        audio/miniaudio.c
        audio/operations.cpp
)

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
            ${PROJECT_SOURCE_DIR}/include/nori/core/fixed_timestep.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/hash.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/multicast_delegate.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/rtti.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/slot_map.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/time.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/timer.hpp
    PRIVATE
        core/abort.cpp
        core/encoding.cpp
        core/fixed_timestep.cpp
        core/timer.cpp
)

if(WIN32)
    target_sources(nori
        PUBLIC
            FILE_SET HEADERS
            BASE_DIRS ${PROJECT_SOURCE_DIR}/include
            FILES
                ${PROJECT_SOURCE_DIR}/include/nori/core/win32.hpp
    )
endif()

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/ecs.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/command_buffer.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/component_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/component_type.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/entity_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/singleton_manager.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/type_id.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/detail/view.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/entity.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/schedule.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/system.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/ecs/world.hpp
    PRIVATE
        ecs/command_buffer.cpp
        ecs/component_manager.cpp
        ecs/entity_manager.cpp
        ecs/schedule.cpp
        ecs/world.cpp
)

if(WIN32)
    target_sources(nori
        PRIVATE
            FILE_SET shaders TYPE nori_hlsl
            FILES
                graphics/shader/blit.ps.hlsl
                graphics/shader/blit.vs.hlsl
                graphics/shader/primitive.ps.hlsl
                graphics/shader/primitive.vs.hlsl
                graphics/shader/text.ps.hlsl
                graphics/shader/text.vs.hlsl
        PUBLIC
            FILE_SET HEADERS
            BASE_DIRS ${PROJECT_SOURCE_DIR}/include
            FILES
                ${PROJECT_SOURCE_DIR}/include/nori/graphics.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/buffer.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/circle.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/compare_op.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/compute_encoder.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/compute_pass.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/ellipse.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/error_code.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/line.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/operations.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/pipeline.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/polygon.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/rect.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/render_encoder.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/render_pass.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/sampler.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/swap_chain.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/text.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/texture.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/transfer.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/viewport.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/graphics/win32.hpp
        PRIVATE
            graphics/command_buffer.hpp
            graphics/command_manager.cpp
            graphics/command_manager.hpp
            graphics/command_queue.cpp
            graphics/command_queue.hpp
            graphics/compare_op.hpp
            graphics/compute_encoder.cpp
            graphics/compute_encoder_internal.hpp
            graphics/config.hpp
            graphics/context.cpp
            graphics/context.hpp
            graphics/context_frame.cpp
            graphics/context_resource.cpp
            graphics/descriptor_allocator.cpp
            graphics/descriptor_allocator.hpp
            graphics/format.cpp
            graphics/format.hpp
            graphics/operations.cpp
            graphics/path_geometry.cpp
            graphics/path_geometry.hpp
            graphics/render_encoder.cpp
            graphics/render_encoder_internal.hpp
            graphics/rendering/renderer.cpp
            graphics/rendering/renderer.hpp
            graphics/rendering/renderer_draw.cpp
            graphics/rendering/renderer_primitive.cpp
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
            graphics/shader/blit.hlsli
            graphics/shader/primitive.hlsli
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
    )

    set_source_files_properties(
        graphics/shader/blit.hlsli
        graphics/shader/primitive.hlsli
        PROPERTIES HEADER_FILE_ONLY TRUE
    )
    set_source_files_properties(${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
        PROPERTIES SKIP_LINTING ON
    )
endif()

if(NORI_ENABLE_IMGUI)
    add_subdirectory(graphics/imgui)
    target_sources(nori
        PRIVATE
            graphics/imgui/imgui_accessor.cpp
            graphics/imgui/imgui_context.cpp
            graphics/imgui/imgui_context.hpp
            $<TARGET_OBJECTS:nori_imgui_objects>
    )
endif()

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/math.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/basic_vector.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/bvh.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/curve.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/easing.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/geometry.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/hash_grid.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/integer_vector.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/intersection.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/matrix.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/noise.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/quaternion.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/random.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/transform.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/vector.hpp
    PRIVATE
        math/collision.cpp
        math/collision.hpp
        math/contact.cpp
        math/easing.cpp
        math/geometry.cpp
        math/intersection.cpp
        math/matrix.cpp
        math/noise.cpp
        math/quaternion.cpp
        math/random.cpp
        math/sweep.cpp
        math/transform.cpp
        math/vector.cpp
)

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/platform.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/console.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/error_code.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/event.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/input.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/platform/path.hpp
    PRIVATE
        platform/common.hpp
)

if(WIN32)
    target_sources(nori
        PUBLIC
            FILE_SET HEADERS
            BASE_DIRS ${PROJECT_SOURCE_DIR}/include
            FILES
                ${PROJECT_SOURCE_DIR}/include/nori/platform/clipboard.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/platform/display.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/platform/keyboard.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/platform/mouse.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/platform/win32.hpp
                ${PROJECT_SOURCE_DIR}/include/nori/platform/window.hpp
        PRIVATE
            platform/win32/clipboard.cpp
            platform/win32/console.cpp
            platform/win32/display.cpp
            platform/win32/event.cpp
            platform/win32/event_queue.hpp
            platform/win32/icon.cpp
            platform/win32/icon.hpp
            platform/win32/input.cpp
            platform/win32/input.hpp
            platform/win32/mouse.cpp
            platform/win32/path.cpp
            platform/win32/raw_input.cpp
            platform/win32/raw_input.hpp
            platform/win32/text_input.cpp
            platform/win32/text_input.hpp
            platform/win32/window.cpp
            platform/win32/window_state.hpp
    )
else()
    target_sources(nori PRIVATE
        platform/linux/console_events.cpp
        platform/linux/path.cpp
    )
endif()

target_sources(nori
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/resource.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/audio.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/binary.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/error_code.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/image.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/model.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/operations.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/path.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/resource/value.hpp
    PRIVATE
        resource/codec/compression.cpp
        resource/codec/compression.hpp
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
        resource/context_edit.cpp
        resource/context_load.cpp
        resource/context_query.cpp
        resource/file_registry.cpp
        resource/file_registry.hpp
        resource/hierarchy.cpp
        resource/hierarchy.hpp
        resource/loader.cpp
        resource/loader.hpp
        resource/model/format.cpp
        resource/model/format.hpp
        resource/model/reader.cpp
        resource/model/reader.hpp
        resource/model/writer.cpp
        resource/model/writer.hpp
        resource/operations.cpp
        resource/path.cpp
        resource/property.cpp
        resource/property.hpp
)

target_include_directories(nori SYSTEM PRIVATE
    "${cgltf_SOURCE_DIR}"
    "${miniaudio_SOURCE_DIR}"
    "${nori_dxc_include_dir}"
    "${stb_image_SOURCE_DIR}"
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
    MA_NO_ENCODING
    MA_NO_GENERATION
    MA_NO_NULL
    MA_NO_RESOURCE_MANAGER
    STBI_NO_STDIO
    STBI_ONLY_JPEG
    STBI_ONLY_PNG
)
if(WIN32)
    target_compile_definitions(nori PRIVATE USING_DIRECTX_HEADERS)
endif()
if(NORI_ENABLE_IMGUI)
    target_compile_definitions(nori PRIVATE
        NORI_ENABLE_IMGUI
        $<TARGET_PROPERTY:nori_imgui,INTERFACE_COMPILE_DEFINITIONS>
    )
endif()

target_link_libraries(nori PRIVATE
    Threads::Threads
    ${CMAKE_DL_LIBS}
    "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectXTex>$<INSTALL_INTERFACE:nori::directxtex>"
    "$<BUILD_LOCAL_INTERFACE:zstd::libzstd_static>$<INSTALL_INTERFACE:nori::zstd>"
)
if(WIN32)
    target_link_libraries(nori PRIVATE
        "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectX-Headers>"
        "$<BUILD_LOCAL_INTERFACE:Microsoft::DirectX-Guids>$<INSTALL_INTERFACE:nori::directx_guids>"
        d2d1 d3d12 dwrite dxgi gdi32 imm32 ole32 shell32 user32 uuid
    )
else()
    target_link_libraries(nori PRIVATE m)
endif()
if(NORI_ENABLE_IMGUI)
    target_link_libraries(nori PRIVATE d3dcompiler dwmapi)
endif()

if(WIN32)
    set_property(TARGET nori PROPERTY NORI_SHADER_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/graphics/shader/blit.hlsli
        ${CMAKE_CURRENT_SOURCE_DIR}/graphics/shader/primitive.hlsli
        ${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
    )
endif()

if(NORI_INSTALL)
    install(FILES $<TARGET_FILE:Microsoft::DirectXTex> $<TARGET_FILE:zstd::libzstd_static>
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
