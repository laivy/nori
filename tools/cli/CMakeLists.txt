add_library(nori_cli_core STATIC)
add_library(nori::cli_core ALIAS nori_cli_core)

target_sources(nori_cli_core
    PRIVATE
        command/batch.cpp
        command/command.cpp
        command/command.hpp
        command/common.cpp
        command/common.hpp
        command/del.cpp
        command/diff.cpp
        command/exists.cpp
        command/get.cpp
        command/import.cpp
        command/property.cpp
        command/property.hpp
        command/rename.cpp
        command/reorder.cpp
        command/session.cpp
        command/session.hpp
        command/session_commit.cpp
        command/set.cpp
        command/transfer.cpp
        command/tree.cpp
        protocol.cpp
        protocol.hpp
)

target_include_directories(nori_cli_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

nori_configure_target(nori_cli_core)

target_link_libraries(nori_cli_core PUBLIC
    nori::nori
    nlohmann_json::nlohmann_json
)

set(nori_cli_dir "${CMAKE_CURRENT_BINARY_DIR}")
if(CMAKE_CONFIGURATION_TYPES)
    string(APPEND nori_cli_dir "/$<CONFIG>")
endif()
cmake_path(GET nori_dxc_library FILENAME nori_dxc_filename)
set(nori_cli_dxc "${nori_cli_dir}/${nori_dxc_filename}")

add_executable(nori_cli)

add_custom_command(
    OUTPUT "${nori_cli_dxc}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${nori_dxc_library}" "${nori_cli_dxc}"
    DEPENDS "${nori_dxc_library}"
    VERBATIM
)

target_sources(nori_cli PRIVATE main.cpp "${nori_cli_dxc}")

nori_configure_target(nori_cli)

target_link_libraries(nori_cli PRIVATE nori::cli_core)

set_target_properties(nori_cli PROPERTIES
    OUTPUT_NAME nori
    RUNTIME_OUTPUT_DIRECTORY "${nori_cli_dir}"
)
if(NOT WIN32)
    set_property(TARGET nori_cli APPEND PROPERTY BUILD_RPATH "$ORIGIN")
    if(NORI_INSTALL)
        set_property(TARGET nori_cli APPEND PROPERTY INSTALL_RPATH "$ORIGIN")
    endif()
endif()

if(NORI_INSTALL)
    install(TARGETS nori_cli
        RUNTIME
            DESTINATION nori/scripts
            COMPONENT skill
            EXCLUDE_FROM_ALL
            CONFIGURATIONS Release
    )
    install(FILES "${nori_dxc_library}"
        DESTINATION nori/scripts
        COMPONENT skill
        EXCLUDE_FROM_ALL
        CONFIGURATIONS Release
    )
    install(
        FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/docs/SKILL.md"
            "${PROJECT_SOURCE_DIR}/LICENSE"
            "${nori_skill_notices_file}"
        DESTINATION nori
        COMPONENT skill
        EXCLUDE_FROM_ALL
        CONFIGURATIONS Release
    )
endif()
