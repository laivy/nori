include(${PROJECT_SOURCE_DIR}/cmake/tests.cmake)

nori_add_test(nori_animation_tests nori::nori unit
    SOURCES
        animation/blending_test.cpp
        animation/sampling_test.cpp
        animation/skinning_test.cpp
)

nori_add_test(nori_application_tests nori::nori unit
    PROPERTIES TIMEOUT 30
    LIBRARIES Threads::Threads
    SOURCES application/loop_test.cpp
)

nori_add_test(nori_asset_tests nori::nori unit
    PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}"
    COMPILE_DEFINITIONS NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
    SOURCES
        asset/audio_test.cpp
        asset/image_test.cpp
        asset/model_test.cpp
        asset/shader_test.cpp
)

nori_add_test(nori_asset_unavailable_tests nori::nori unit
    PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${CMAKE_CURRENT_BINARY_DIR}/missing-dxc/library"
    COMPILE_DEFINITIONS NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
    SOURCES asset/shader_unavailable_test.cpp
)

nori_add_test(nori_audio_tests nori::nori unit
    PROPERTIES TIMEOUT 60 RESOURCE_LOCK nori-audio
    SOURCES
        audio/bus_test.cpp
        audio/sound_test.cpp
        audio/spatial_test.cpp
        audio/voice_test.cpp
)

nori_add_test(nori_core_tests nori::nori unit
    SOURCES
        core/delegate_test.cpp
        core/encoding_test.cpp
        core/endian_test.cpp
        core/fixed_timestep_test.cpp
        core/handle_test.cpp
        core/multicast_delegate_test.cpp
        core/rtti_test.cpp
        core/slot_map_test.cpp
)

nori_add_test(nori_ecs_tests nori::nori unit
    SOURCES
        ecs/command_buffer_test.cpp
        ecs/component_hook_test.cpp
        ecs/schedule_test.cpp
        ecs/world_test.cpp
)

if(WIN32)
    nori_add_test(nori_graphics_tests nori::nori gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        INCLUDE_DIRECTORIES ${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>
        SOURCES
            graphics/compute_test.cpp
            graphics/pipeline_test.cpp
            graphics/primitive_test.cpp
            graphics/render_pass_test.cpp
            graphics/resolve_test.cpp
            graphics/sampler_test.cpp
            graphics/stencil_test.cpp
            graphics/structured_buffer_test.cpp
            graphics/submission_test.cpp
            graphics/text_test.cpp
            graphics/texture_draw_test.cpp
            graphics/transfer_test.cpp
            graphics/viewport_test.cpp
    )
    target_sources(nori_graphics_tests
        PRIVATE
            FILE_SET shaders TYPE nori_hlsl
            FILES
                graphics/accumulate.cs.hlsl
                graphics/color.ps.hlsl
                graphics/comparison.ps.hlsl
                graphics/filter.cs.hlsl
                graphics/glyph_effect.ps.hlsl
                graphics/instance.vs.hlsl
                graphics/move_instances.cs.hlsl
                graphics/multiple_targets.ps.hlsl
                graphics/position.vs.hlsl
                graphics/rotate.cs.hlsl
                graphics/sloped_depth.vs.hlsl
                graphics/stencil.ps.hlsl
                graphics/stencil.vs.hlsl
    )
    set_property(TARGET nori_graphics_tests PROPERTY NORI_SHADER_DEPENDS
        ${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
    )
endif()

if(NORI_ENABLE_IMGUI)
    nori_add_test(nori_imgui_tests nori::graphics::imgui gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        SOURCES
            imgui/lifetime_test.cpp
            imgui/render_test.cpp
    )
endif()

nori_add_test(nori_math_tests nori::nori unit
    SOURCES
        math/bvh_test.cpp
        math/contact_test.cpp
        math/curve_test.cpp
        math/easing_test.cpp
        math/geometry_test.cpp
        math/hash_grid_test.cpp
        math/intersection_test.cpp
        math/matrix_test.cpp
        math/noise_test.cpp
        math/quaternion_test.cpp
        math/random_test.cpp
        math/sweep_test.cpp
        math/transform_test.cpp
        math/vector_test.cpp
)

nori_add_test(nori_platform_tests nori::nori unit
    PROPERTIES TIMEOUT 30
    LIBRARIES Threads::Threads
    SOURCES
        platform/event_test.cpp
        platform/path_test.cpp
)
if(WIN32)
    target_sources(nori_platform_tests PRIVATE
        platform/clipboard_test.cpp
        platform/console_test.cpp
        platform/cursor_test.cpp
        platform/display_test.cpp
        platform/file_drop_test.cpp
        platform/text_input_test.cpp
        platform/window_test.cpp
    )
else()
    target_sources(nori_platform_tests PRIVATE platform/linux_console_test.cpp)
endif()

nori_add_test(nori_resource_tests nori::nori unit
    PROPERTIES TIMEOUT 300
    LIBRARIES Threads::Threads
    SOURCES
        resource/codec_test.cpp
        resource/file_registry_test.cpp
        resource/lifecycle_test.cpp
        resource/loading_test.cpp
        resource/model_test.cpp
        resource/path_resolution_test.cpp
        resource/path_test.cpp
        resource/save_test.cpp
        resource/structure_test.cpp
        resource/value_test.cpp
)

if(NORI_BUILD_CLI)
    nori_add_test(nori_cli_tests nori::cli_core unit
        PROPERTIES TIMEOUT 600
        SOURCES
            cli/batch_test.cpp
            cli/command_test.cpp
            cli/protocol_test.cpp
    )

    nori_add_test(nori_cli_import_tests nori::cli_core integration
        PROPERTIES TIMEOUT 600 ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}"
        COMPILE_DEFINITIONS NORI_GLTF_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/triangle.gltf"
        SOURCES cli/import_test.cpp
    )
endif()
