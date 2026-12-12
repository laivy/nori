include(${PROJECT_SOURCE_DIR}/cmake/tests.cmake)

nori_add_test(nori_core_tests nori::nori unit
    SOURCES
        core/delegate_test.cpp
        core/encoding_test.cpp
        core/endian_test.cpp
        core/handle_test.cpp
        core/multicast_delegate_test.cpp
        core/rtti_test.cpp
        core/slot_map_test.cpp
)

nori_add_test(nori_ecs_tests nori::nori unit
    SOURCES
        ecs/command_buffer_test.cpp
        ecs/component_hook_test.cpp
        ecs/system_scheduler_test.cpp
        ecs/world_test.cpp
)

nori_add_test(nori_math_tests nori::nori unit
    SOURCES
        math/bvh_test.cpp
        math/geometry_test.cpp
        math/hash_grid_test.cpp
        math/intersection_test.cpp
        math/matrix_test.cpp
        math/quaternion_test.cpp
        math/transform_test.cpp
        math/vector_test.cpp
)

nori_add_test(nori_resource_tests nori::nori unit
    PROPERTIES TIMEOUT 300
    LIBRARIES Threads::Threads
    SOURCES
        resource/codec_test.cpp
        resource/file_registry_test.cpp
        resource/lifecycle_test.cpp
        resource/loading_test.cpp
        resource/path_resolution_test.cpp
        resource/path_test.cpp
        resource/save_test.cpp
        resource/structure_test.cpp
        resource/value_test.cpp
)

nori_add_test(nori_asset_tests nori::nori unit
    PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}"
    SOURCES
        asset/image_test.cpp
        asset/model_test.cpp
        asset/shader_test.cpp
)
target_compile_definitions(nori_asset_tests PRIVATE
    NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
    NORI_UFBX_AXES_PATH="${ufbx_SOURCE_DIR}/data/blender_axes/axes_nypz_7400_binary.fbx"
    NORI_UFBX_SKIN_PATH="${ufbx_SOURCE_DIR}/data/max_transformed_skin_7500_ascii.fbx"
)

nori_add_test(nori_asset_unavailable_tests nori::nori unit
    PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${CMAKE_CURRENT_BINARY_DIR}/missing-dxc/library"
    SOURCES asset/shader_unavailable_test.cpp
)
target_compile_definitions(nori_asset_unavailable_tests PRIVATE
    NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
)

if(WIN32)
    nori_add_test(nori_graphics_tests nori::nori gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        INCLUDE_DIRECTORIES ${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>
        SOURCES
            graphics/pipeline_test.cpp
            graphics/render_pass_test.cpp
            graphics/resolve_test.cpp
            graphics/stencil_test.cpp
            graphics/submission_test.cpp
            graphics/text_test.cpp
            graphics/transfer_test.cpp
    )
    target_sources(nori_graphics_tests PRIVATE FILE_SET shaders TYPE nori_hlsl
        FILES
            graphics/multiple_targets.ps.hlsl
            graphics/stencil.ps.hlsl
            graphics/stencil.vs.hlsl
    )
endif()

if(TARGET nori::graphics::imgui)
    nori_add_test(nori_imgui_tests nori::graphics::imgui gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        SOURCES
            imgui/lifetime_test.cpp
            imgui/render_test.cpp
    )
endif()

if(TARGET nori::cli_core)
    nori_add_test(nori_cli_tests nori::cli_core unit
        PROPERTIES TIMEOUT 600
        SOURCES
            cli/command_test.cpp
            cli/protocol_test.cpp)
    set_tests_properties(nori_cli_tests PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}")

    nori_add_test(nori_cli_import_tests nori::cli_core integration
        PROPERTIES TIMEOUT 600
        SOURCES cli/import_test.cpp)
    target_compile_definitions(nori_cli_import_tests
        PRIVATE
            NORI_UFBX_CUBE_PATH="${ufbx_SOURCE_DIR}/data/blender_272_cube_7400_binary.fbx"
            NORI_UFBX_SKIN_PATH="${ufbx_SOURCE_DIR}/data/max_transformed_skin_7500_ascii.fbx"
            NORI_UFBX_OTHER_SKIN_PATH="${ufbx_SOURCE_DIR}/data/maya_skinned_pivot_7700_ascii.fbx"
            NORI_UFBX_TEXTURED_PATH="${ufbx_SOURCE_DIR}/data/maya_textured_cube_7500_ascii.fbx"
            NORI_UFBX_TEXTURE_DIR="${ufbx_SOURCE_DIR}/data/textures"
            NORI_UFBX_MULTI_ANIM_PATH="${ufbx_SOURCE_DIR}/data/synthetic_anim_stack_no_props_7100_ascii.fbx"
    )
    set_tests_properties(nori_cli_import_tests PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}")
endif()
