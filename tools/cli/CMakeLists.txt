add_library(nori_cli_core STATIC)
add_library(nori::cli_core ALIAS nori_cli_core)

target_sources(nori_cli_core
    PRIVATE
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
        command/set.cpp
        command/transfer.cpp
        command/tree.cpp
        protocol.cpp
        protocol.hpp
)

target_include_directories(nori_cli_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
nori_configure_target(nori_cli_core)
target_link_libraries(nori_cli_core
    PUBLIC
        nori::nori
        nlohmann_json::nlohmann_json
)

add_executable(nori_cli)

target_sources(nori_cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp)
nori_configure_target(nori_cli)
target_link_libraries(nori_cli PRIVATE nori_cli_core)
set_target_properties(nori_cli PROPERTIES OUTPUT_NAME nori)

if(NORI_INSTALL AND NOT WIN32)
    file(RELATIVE_PATH nori_cli_libdir "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
    set_property(TARGET nori_cli APPEND PROPERTY INSTALL_RPATH "$ORIGIN/${nori_cli_libdir}")
endif()

nori_copy_dxcompiler(nori_cli)

if(NORI_INSTALL)
    install(TARGETS nori_cli
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        CONFIGURATIONS Release
    )
endif()
