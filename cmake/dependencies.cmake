include_guard(GLOBAL)

find_package(Threads REQUIRED)

block(SCOPE_FOR DIAGNOSTICS)
    cmake_diagnostic(SET CMD_NON_TARGET_DIRECTIVE IGNORE)
    include(FetchContent)
endblock()

set(nori_sdk_notices_file "${PROJECT_BINARY_DIR}/sdk/THIRD_PARTY_NOTICES.txt")
set(nori_skill_notices_file "${PROJECT_BINARY_DIR}/skill/THIRD_PARTY_NOTICES.txt")

if(NORI_INSTALL)
    file(WRITE "${nori_sdk_notices_file}" "Third-party licenses and notices\n")
    if(NORI_BUILD_CLI)
        file(WRITE "${nori_skill_notices_file}" "Third-party licenses and notices\n")
    endif()
endif()

function(nori_register_package_license source_file notice_name)
    cmake_parse_arguments(ARG "" "" "COMPONENTS" ${ARGN})
    if(NOT ARG_COMPONENTS)
        set(ARG_COMPONENTS sdk skill)
    endif()

    if(NOT EXISTS "${source_file}")
        message(FATAL_ERROR "Required package license file was not found: ${source_file}")
    endif()

    file(READ "${source_file}" notice)
    string(CONCAT entry
        "\n================================================================\n"
        "${notice_name}\n"
        "================================================================\n\n"
        "${notice}\n"
    )
    if("sdk" IN_LIST ARG_COMPONENTS)
        file(APPEND "${nori_sdk_notices_file}" "${entry}")
    endif()
    if("skill" IN_LIST ARG_COMPONENTS AND NORI_BUILD_CLI)
        file(APPEND "${nori_skill_notices_file}" "${entry}")
    endif()
endfunction()

if(NOT WIN32)
    set(nori_directx_headers_options OVERRIDE_FIND_PACKAGE)

    FetchContent_Declare(
        DirectXMath
        URL https://codeload.github.com/microsoft/DirectXMath/tar.gz/refs/tags/jun2026
        URL_HASH SHA256=cb46002679b16a25fd11d0a2a13f6a7c7bf9c51bf04258fb5485e5b839da8474
        DOWNLOAD_NO_PROGRESS TRUE
        EXCLUDE_FROM_ALL
        SYSTEM
        OVERRIDE_FIND_PACKAGE
    )

    FetchContent_Declare(
        DirectX-SAL
        URL https://raw.githubusercontent.com/dotnet/runtime/v9.0.2/src/coreclr/pal/inc/rt/sal.h
        URL_HASH SHA256=e26ee611231a859b5a800eb2e1606e7ca03b8e3981d7c98cf1ca20c89b658b68
        DOWNLOAD_NO_EXTRACT TRUE
        DOWNLOAD_NAME sal.h
        DOWNLOAD_NO_PROGRESS TRUE
    )

    FetchContent_Declare(
        DirectX-SAL-License
        URL https://raw.githubusercontent.com/dotnet/runtime/v9.0.2/LICENSE.TXT
        URL_HASH SHA256=cfc21f5e8bd655ae997eec916138b707b1d290b83272c02a95c9f821b8c87310
        DOWNLOAD_NO_EXTRACT TRUE
        DOWNLOAD_NAME LICENSE.TXT
        DOWNLOAD_NO_PROGRESS TRUE
    )
endif()

FetchContent_Declare(
    DirectX-Headers
    URL https://github.com/microsoft/DirectX-Headers/archive/9e393d6d8a3b30dcc6f2806ef604ec16a27b0d7e.tar.gz
    URL_HASH SHA256=5b9ab816a4eebea0261e59b4f1e2885f901d7df629c41c7d6b5f8770c52283b1
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
    ${nori_directx_headers_options}
)

if(WIN32)
    set(nori_dxc_archive dxc_2026_09_29.zip)
    set(nori_dxc_sha256 ad31b1fc8443175d204f77a611fdb3ef2ec42759bdc2f1167368de24a4a7e7f1)
else()
    set(nori_dxc_archive linux_dxc_2026_09_28.x86_x64.tar.gz)
    set(nori_dxc_sha256 96faadc7f5c282d2ffda49804beb4c3ee38127bc252b723234e3c5cdf7aa39a1)
endif()

FetchContent_Declare(
    DirectXShaderCompiler
    URL https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2609/${nori_dxc_archive}
    URL_HASH SHA256=${nori_dxc_sha256}
    DOWNLOAD_NO_PROGRESS TRUE
)

FetchContent_Declare(
    DirectXTex
    URL https://github.com/microsoft/DirectXTex/archive/refs/tags/may2026.tar.gz
    URL_HASH SHA256=204ae68a66fb15d87867d836efbac9ae5aa799ca2a1867024d96a8168fa3651f
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_Declare(
    imgui
    URL https://github.com/ocornut/imgui/archive/144727fad6ded3055d388dadc4072c9c25ee1891.tar.gz
    URL_HASH SHA256=030bb83d923df2e51ab9ec0b899675ec677b7644caf93851f13994a0723b3ce5
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_Declare(
    lodepng
    URL https://codeload.github.com/lvandeve/lodepng/tar.gz/ed6fe5825c6a4fbb7f58ab35a4231c7543cd452a
    URL_HASH SHA256=c2459a3f9145258f901d262576f7a56ca08087d3b3efeee3ae033c0952120803
    DOWNLOAD_NO_PROGRESS TRUE
)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_Declare(
    ufbx
    URL https://github.com/ufbx/ufbx/archive/fcc5d6ba444cfd3eb80677dba5e37e493941abe5.tar.gz
    URL_HASH SHA256=158ab0d66c789afb0a85a06d2ac40366c399d18c82cbda3acd43afb1838471a5
    DOWNLOAD_NO_PROGRESS TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)

block(SCOPE_FOR POLICIES VARIABLES)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(DXHEADERS_BUILD_GOOGLE_TEST OFF)
    set(DXHEADERS_BUILD_TEST OFF)
    set(DXHEADERS_INSTALL OFF)
    FetchContent_MakeAvailable(DirectX-Headers)
endblock()
if(NORI_INSTALL)
    FetchContent_GetProperties(DirectX-Headers)
    nori_register_package_license(
        "${directx-headers_SOURCE_DIR}/LICENSE"
        directx-headers-LICENSE.txt
    )
endif()

FetchContent_MakeAvailable(DirectXShaderCompiler)
set(nori_dxc_runtime_dir "${PROJECT_BINARY_DIR}/dxc-runtime")
if(WIN32)
    set(nori_dxc_include_dir "${directxshadercompiler_SOURCE_DIR}/inc")
    set(nori_dxc_library "${nori_dxc_runtime_dir}/dxcompiler.dll")
    configure_file("${directxshadercompiler_SOURCE_DIR}/bin/x64/dxcompiler.dll" "${nori_dxc_library}" COPYONLY)
    configure_file("${directxshadercompiler_SOURCE_DIR}/bin/x64/dxc.exe" "${nori_dxc_runtime_dir}/dxc.exe" COPYONLY)
    add_executable(nori_dxc IMPORTED)
    set_target_properties(nori_dxc PROPERTIES IMPORTED_LOCATION "${nori_dxc_runtime_dir}/dxc.exe")
else()
    set(nori_dxc_include_dir "${directxshadercompiler_SOURCE_DIR}/include/dxc")
    set(nori_dxc_library "${nori_dxc_runtime_dir}/libdxcompiler.so")
    configure_file("${directxshadercompiler_SOURCE_DIR}/lib/libdxcompiler.so" "${nori_dxc_library}" COPYONLY)
endif()

if(NORI_INSTALL)
    nori_register_package_license("${directxshadercompiler_SOURCE_DIR}/LICENSE-MS.txt" dxcompiler-LICENSE-MS.txt)
    nori_register_package_license("${directxshadercompiler_SOURCE_DIR}/LICENSE-LLVM.txt" dxcompiler-LICENSE-LLVM.txt)
    if(EXISTS "${directxshadercompiler_SOURCE_DIR}/ThirdPartyNotices.txt")
        nori_register_package_license("${directxshadercompiler_SOURCE_DIR}/ThirdPartyNotices.txt" dxcompiler-ThirdPartyNotices.txt)
    endif()
endif()

if(NOT WIN32)
    block(SCOPE_FOR POLICIES VARIABLES)
        set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
        set(BUILD_TESTING OFF)
        set(CMAKE_SKIP_INSTALL_RULES ON)
        FetchContent_MakeAvailable(DirectXMath)
    endblock()
    FetchContent_MakeAvailable(DirectX-SAL)
    add_library(Microsoft::DirectXMath ALIAS DirectXMath)
    target_include_directories(DirectXMath SYSTEM INTERFACE "$<BUILD_INTERFACE:${directx-sal_SOURCE_DIR}>")
    if(NORI_INSTALL)
        FetchContent_GetProperties(DirectXMath)
        FetchContent_MakeAvailable(DirectX-SAL-License)
        nori_register_package_license("${directxmath_SOURCE_DIR}/LICENSE" directxmath-LICENSE.txt)
        nori_register_package_license("${directx-sal-license_SOURCE_DIR}/LICENSE.TXT" sal-LICENSE.txt)
    endif()
endif()

block(SCOPE_FOR POLICIES VARIABLES)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TOOLS OFF)
    set(BUILD_SAMPLE OFF)
    set(BUILD_DX11 OFF)
    set(BUILD_DX12 OFF)
    set(BC_USE_OPENMP OFF)
    set(ENABLE_OPENEXR_SUPPORT OFF)
    set(ENABLE_LIBJPEG_SUPPORT OFF)
    set(ENABLE_LIBPNG_SUPPORT OFF)
    set(CMAKE_SKIP_INSTALL_RULES ON)
    FetchContent_MakeAvailable(DirectXTex)
endblock()
add_library(nori::directxtex ALIAS DirectXTex)
set_target_properties(DirectXTex PROPERTIES COMPILE_WARNING_AS_ERROR OFF)

FetchContent_MakeAvailable(lodepng ufbx)
if(NORI_INSTALL)
    FetchContent_GetProperties(DirectXTex)
    nori_register_package_license("${directxtex_SOURCE_DIR}/LICENSE" directxtex-LICENSE.txt)
    nori_register_package_license("${ufbx_SOURCE_DIR}/LICENSE" ufbx-LICENSE.txt)

    file(READ "${lodepng_SOURCE_DIR}/lodepng.h" nori_lodepng_header LIMIT 4096)
    string(REGEX MATCH "^/\\*[^*]*\\*/" nori_lodepng_license "${nori_lodepng_header}")
    if(NOT nori_lodepng_license)
        message(FATAL_ERROR "LodePNG license notice was not found.")
    endif()
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lodepng-LICENSE.txt" "${nori_lodepng_license}\n")
    nori_register_package_license("${CMAKE_CURRENT_BINARY_DIR}/lodepng-LICENSE.txt" lodepng-LICENSE.txt)
endif()

function(nori_copy_dxcompiler target)
    if(NOT WIN32)
        set_property(TARGET ${target} APPEND PROPERTY BUILD_RPATH "$ORIGIN")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${nori_dxc_library}"
            $<TARGET_FILE_DIR:${target}>
        VERBATIM
    )
endfunction()

if(NORI_ENABLE_IMGUI)
    FetchContent_MakeAvailable(imgui)
    if(NORI_INSTALL)
        nori_register_package_license(
            "${imgui_SOURCE_DIR}/LICENSE.txt"
            imgui-LICENSE.txt
            COMPONENTS sdk
        )
    endif()
endif()

if(NORI_BUILD_CLI)
    FetchContent_MakeAvailable(nlohmann_json)
    if(NORI_INSTALL)
        nori_register_package_license(
            "${nlohmann_json_SOURCE_DIR}/LICENSE.MIT"
            nlohmann-json-LICENSE.txt
            COMPONENTS skill
        )
    endif()
endif()

if(NORI_BUILD_TESTS)
    block(SCOPE_FOR POLICIES VARIABLES)
        set(gtest_force_shared_crt ON)
        set(INSTALL_GTEST OFF)
        FetchContent_MakeAvailable(googletest)
    endblock()
endif()
