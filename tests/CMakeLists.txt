include(${PROJECT_SOURCE_DIR}/cmake/tests.cmake)
include(${PROJECT_SOURCE_DIR}/cmake/shaders.cmake)

nori_add_test(nori_core_tests nori::nori unit
    SOURCES
        core/delegate_test.cpp
        core/encoding_test.cpp
        core/endian_test.cpp
        core/hash_test.cpp
        core/multicast_delegate_test.cpp
        core/rtti_test.cpp
        core/slot_map_test.cpp
        core/timer_test.cpp
)

nori_add_test(nori_math_tests nori::nori unit
    SOURCES
        math/matrix_test.cpp
        math/quaternion_test.cpp
        math/transform_test.cpp
        math/vector_test.cpp
)

nori_add_test(nori_resource_tests nori::nori unit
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
    SOURCES asset/shader_test.cpp
)
target_compile_definitions(nori_asset_tests PRIVATE
    NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
)

nori_add_test(nori_asset_unavailable_tests nori::nori unit
    PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${CMAKE_CURRENT_BINARY_DIR}/missing-dxc/library"
    SOURCES asset/shader_unavailable_test.cpp
)
target_compile_definitions(nori_asset_unavailable_tests PRIVATE
    NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/asset/shader/sample.vs.hlsl"
)

if(WIN32)
    add_library(nori_graphics_test_support STATIC)
    target_sources(nori_graphics_test_support PRIVATE
        graphics/diagnostics_test_helpers.cpp
        graphics/text_test_helpers.cpp
    )
    target_include_directories(nori_graphics_test_support
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/graphics
            ${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>
        PRIVATE
            ${PROJECT_SOURCE_DIR}/src/graphics
    )
    nori_configure_target(nori_graphics_test_support)
    target_link_libraries(nori_graphics_test_support
        PRIVATE
            nori::nori
            GTest::gtest
        PUBLIC
            Microsoft::DirectX-Headers
    )

    nori_add_test(nori_graphics_tests nori::nori gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        LIBRARIES nori_graphics_test_support Threads::Threads
        SOURCES
            graphics/command_encoder_test.cpp
            graphics/frame_upload_buffer_lifetime_test.cpp
            graphics/frame_upload_buffer_test.cpp
            graphics/graphics_test.cpp
            graphics/line_test.cpp
            graphics/rect_test.cpp
            graphics/text_test.cpp
            graphics/transfer_order_test.cpp
    )

    nori_add_test(nori_graphics_backend_tests nori::nori "gpu;backend"
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        LIBRARIES nori_graphics_test_support Threads::Threads
        INCLUDE_DIRECTORIES ${PROJECT_SOURCE_DIR}/src/graphics
        SOURCES
            graphics/frame_data_backend_test.cpp
            graphics/lifetime_backend_test.cpp
            graphics/queue_backend_test.cpp
            graphics/recording_backend_test.cpp
            graphics/resource_lifetime_backend_test.cpp
            graphics/submission_backend_test.cpp
            graphics/text_failure_backend_test.cpp
    )

    foreach(source IN ITEMS
        graphics/shader/quad.ps.hlsl
        graphics/shader/quad.vs.hlsl
        graphics/shader/sample.ps.hlsl
        graphics/shader/sample.vs.hlsl
        graphics/shader/text_effect.ps.hlsl
        graphics/shader/text_identity.ps.hlsl
        graphics/shader/text_identity.vs.hlsl
        graphics/shader/text_masks.ps.hlsl
        graphics/shader/text_translate.vs.hlsl
    )
        nori_compile_shader(nori_graphics_test_support
            "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
            "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>/test_shader"
            graphics/shader/quad.hlsli
            ${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli
        )
        target_sources(nori_graphics_test_support PRIVATE "${source}")
        set_source_files_properties("${source}" PROPERTIES HEADER_FILE_ONLY TRUE)
    endforeach()
    target_sources(nori_graphics_test_support PRIVATE graphics/shader/quad.hlsli)
endif()

if(TARGET nori::graphics::imgui)
    nori_add_test(nori_imgui_tests nori::graphics::imgui gpu
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        LIBRARIES nori_graphics_test_support
        SOURCES
            imgui/lifetime_test.cpp
            imgui/render_test.cpp
    )

    nori_add_test(nori_imgui_backend_tests nori::graphics::imgui "gpu;backend"
        PROPERTIES TIMEOUT 300 RESOURCE_LOCK nori-gpu
        LIBRARIES nori_graphics_test_support Threads::Threads
        INCLUDE_DIRECTORIES ${PROJECT_SOURCE_DIR}/src/graphics
        SOURCES imgui/viewport_lifetime_backend_test.cpp)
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
            NORI_UFBX_AXES_PATH="${ufbx_SOURCE_DIR}/data/blender_axes/axes_nypz_7400_binary.fbx"
            NORI_UFBX_CUBE_PATH="${ufbx_SOURCE_DIR}/data/blender_272_cube_7400_binary.fbx"
            NORI_UFBX_SKIN_PATH="${ufbx_SOURCE_DIR}/data/max_transformed_skin_7500_ascii.fbx"
            NORI_UFBX_OTHER_SKIN_PATH="${ufbx_SOURCE_DIR}/data/maya_skinned_pivot_7700_ascii.fbx"
            NORI_UFBX_TEXTURED_PATH="${ufbx_SOURCE_DIR}/data/maya_textured_cube_7500_ascii.fbx"
            NORI_UFBX_TEXTURE_DIR="${ufbx_SOURCE_DIR}/data/textures"
            NORI_UFBX_MULTI_ANIM_PATH="${ufbx_SOURCE_DIR}/data/synthetic_anim_stack_no_props_7100_ascii.fbx"
    )
    set_tests_properties(nori_cli_import_tests PROPERTIES ENVIRONMENT "NORI_DXC_PATH=${nori_dxc_library}")
endif()
