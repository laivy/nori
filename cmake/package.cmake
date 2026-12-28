include_guard(GLOBAL)

include(CMakePackageConfigHelpers)

set(nori_install_targets nori)
if(NORI_ENABLE_IMGUI)
    list(APPEND nori_install_targets nori_imgui)
endif()

install(TARGETS ${nori_install_targets}
    EXPORT nori_targets
    ARCHIVE
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
        COMPONENT sdk
    FILE_SET HEADERS
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        COMPONENT sdk
    FILE_SET imgui_headers
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/imgui
        COMPONENT sdk
)

if(WIN32)
    set(nori_directx_library DirectX-Guids)
    set(nori_dxc_destination "${CMAKE_INSTALL_BINDIR}")
else()
    set(nori_directx_library DirectX-Headers)
    set(nori_dxc_destination "${CMAKE_INSTALL_LIBDIR}")
endif()

foreach(library IN ITEMS DirectXTex ${nori_directx_library})
    install(FILES "$<TARGET_FILE:Microsoft::${library}>"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
        RENAME "${CMAKE_STATIC_LIBRARY_PREFIX}${library}${CMAKE_STATIC_LIBRARY_SUFFIX}"
        COMPONENT sdk
    )
endforeach()
install(FILES $<TARGET_FILE:zstd::libzstd_static>
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
    RENAME "${CMAKE_STATIC_LIBRARY_PREFIX}zstd${CMAKE_STATIC_LIBRARY_SUFFIX}"
    COMPONENT sdk
)
install(FILES "${nori_dxc_library}" DESTINATION "${nori_dxc_destination}" COMPONENT sdk)

set(nori_cmake_install_dir "${CMAKE_INSTALL_LIBDIR}/cmake/nori")

configure_package_config_file(
    "${CMAKE_CURRENT_LIST_DIR}/nori-config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/nori-config.cmake"
    INSTALL_DESTINATION "${nori_cmake_install_dir}"
    PATH_VARS CMAKE_INSTALL_LIBDIR
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/nori-config-version.cmake"
    COMPATIBILITY SemanticVersion
)

install(EXPORT nori_targets
    FILE nori-targets.cmake
    NAMESPACE nori::
    DESTINATION "${nori_cmake_install_dir}"
    COMPONENT sdk
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/nori-config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/nori-config-version.cmake"
    DESTINATION "${nori_cmake_install_dir}"
    COMPONENT sdk
)

install(
    FILES
        "${PROJECT_SOURCE_DIR}/README.md"
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${nori_sdk_notices_file}"
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
    COMPONENT sdk
)

if(PROJECT_IS_TOP_LEVEL)
    set(CPACK_PACKAGE_VENDOR nori)
    set(CPACK_INSTALL_CMAKE_PROJECTS "${PROJECT_BINARY_DIR};${PROJECT_NAME};sdk;/")
    if(WIN32)
        set(CPACK_GENERATOR ZIP)
        set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
    else()
        set(CPACK_GENERATOR TGZ)
        set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
    endif()

    string(TOLOWER "${CMAKE_SYSTEM_NAME}" nori_package_system)
    set(nori_package_arch ${CMAKE_GENERATOR_PLATFORM})
    if(NOT nori_package_arch)
        set(nori_package_arch ${CMAKE_SYSTEM_PROCESSOR})
    endif()
    if(nori_package_arch MATCHES "^(AMD64|x86_64)$")
        set(nori_package_arch x64)
    endif()

    if(MSVC)
        set(nori_package_compiler msvc)
        string(REGEX REPLACE "^([0-9]+)([0-9])$" "\\1.\\2" nori_package_compiler_version "${MSVC_TOOLSET_VERSION}")
    else()
        if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            set(nori_package_compiler gcc)
        else()
            string(TOLOWER "${CMAKE_CXX_COMPILER_ID}" nori_package_compiler)
        endif()
        string(REGEX MATCH "^[0-9]+" nori_package_compiler_version "${CMAKE_CXX_COMPILER_VERSION}")
    endif()

    set(CPACK_PACKAGE_FILE_NAME "nori-${PROJECT_VERSION}-${nori_package_system}-${nori_package_arch}-${nori_package_compiler}-${nori_package_compiler_version}")

    include(CPack)

    if(NORI_BUILD_CLI)
        configure_file(
            "${CMAKE_CURRENT_LIST_DIR}/CPackSkillConfig.cmake.in"
            "${PROJECT_BINARY_DIR}/CPackSkillConfig.cmake"
            @ONLY
        )
    endif()
endif()
