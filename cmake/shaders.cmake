include_guard(GLOBAL)

function(nori_shader_patterns rule target file_set output_file_set source patterns)
    cmake_path(GET source STEM LAST_ONLY name)
    if(NOT name MATCHES "^(.+)\\.(vs|ps|cs|gs|hs|ds)$")
        message(FATAL_ERROR "Shader filename must be <name>.<stage>.hlsl: ${source}")
    endif()

    set(${patterns}
        "SHADER_SYMBOL=${CMAKE_MATCH_1}_${CMAKE_MATCH_2}"
        "SHADER_STAGE=${CMAKE_MATCH_2}"
        PARENT_SCOPE
    )
endfunction()

set(shader_output_dir "<CURRENT_BINARY_DIR>/generated/$<CONFIG>/shader")
set(shader_output "${shader_output_dir}/<SHADER_SYMBOL>.hpp")
add_custom_rule(nori_hlsl GLOBAL
    OUTPUT "${shader_output}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${shader_output_dir}"
    COMMAND "$<TARGET_FILE:nori_dxc>"
        -E main -T "<SHADER_STAGE>_6_0" -HV 2021 -WX
        -I "${PROJECT_SOURCE_DIR}/include"
        "$<$<CONFIG:Debug>:-Od>"
        "$<$<CONFIG:Debug>:-Zi>"
        "$<$<CONFIG:Debug>:-Qembed_debug>"
        "$<$<NOT:$<CONFIG:Debug>>:-O3>"
        -Fh "${shader_output}" -Vn "<SHADER_SYMBOL>" "<SOURCE>"
    DEPENDS
        "$<TARGET_FILE:nori_dxc>"
        "${nori_dxc_library}"
        ${shader_deps}
        "${PROJECT_SOURCE_DIR}/include/nori/graphics/shader/text.hlsli"
    CONFIGURATOR FOR_SOURCE nori_shader_patterns
)
