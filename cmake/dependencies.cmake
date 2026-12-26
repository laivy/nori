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
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "COMPONENTS")
    if(NOT arg_COMPONENTS)
        set(arg_COMPONENTS sdk skill)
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
    if("sdk" IN_LIST arg_COMPONENTS)
        file(APPEND "${nori_sdk_notices_file}" "${entry}")
    endif()
    if("skill" IN_LIST arg_COMPONENTS AND NORI_BUILD_CLI)
        file(APPEND "${nori_skill_notices_file}" "${entry}")
    endif()
endfunction()

FetchContent_Declare(
    cgltf
    URL https://github.com/jkuhlmann/cgltf/archive/85cd62382dfea638278962690cf515023f33ed00.tar.gz
    URL_HASH SHA256=793aba47e4bbe7a1a4c5822313e0b187c07cdb0a610d1ff65dcbd0619e90a65b
    DOWNLOAD_NO_PROGRESS TRUE
)

if(NOT WIN32)
    set(nori_directx_headers_options OVERRIDE_FIND_PACKAGE)

    FetchContent_Declare(
        DirectXMath
        URL https://github.com/microsoft/DirectXMath/archive/refs/tags/jun2026.tar.gz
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
)

FetchContent_Declare(
    miniaudio
    URL https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/miniaudio.h
    URL_HASH SHA256=6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e
    DOWNLOAD_NO_EXTRACT TRUE
    DOWNLOAD_NAME miniaudio.h
    DOWNLOAD_NO_PROGRESS TRUE
)

FetchContent_Declare(
    miniaudio_license
    URL https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/LICENSE
    URL_HASH SHA256=457f1b500e0adf6bc059edddfa78a2f62012e7c3bb43476c20e0bd23b25ba0eb
    DOWNLOAD_NO_EXTRACT TRUE
    DOWNLOAD_NAME LICENSE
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
    stb_image
    URL https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image.h
    URL_HASH SHA256=dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020
    DOWNLOAD_NO_EXTRACT TRUE
    DOWNLOAD_NAME stb_image.h
    DOWNLOAD_NO_PROGRESS TRUE
)

FetchContent_Declare(
    stb_image_license
    URL https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/LICENSE
    URL_HASH SHA256=eb36e45c704dd0b59730115523e089b051852625b4db0a6fe76c991900af20e7
    DOWNLOAD_NO_EXTRACT TRUE
    DOWNLOAD_NAME LICENSE
    DOWNLOAD_NO_PROGRESS TRUE
)

FetchContent_Declare(
    zstd
    URL https://github.com/facebook/zstd/releases/download/v1.6.0/zstd-1.6.0.tar.gz
    URL_HASH SHA256=2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
    DOWNLOAD_NO_PROGRESS TRUE
    SOURCE_SUBDIR build/cmake
    EXCLUDE_FROM_ALL
    SYSTEM
)

block(SCOPE_FOR POLICIES VARIABLES)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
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
        set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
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
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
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
add_library(Microsoft::DirectXTex ALIAS DirectXTex)
if(NORI_INSTALL)
    FetchContent_GetProperties(DirectXTex)
    nori_register_package_license("${directxtex_SOURCE_DIR}/LICENSE" directxtex-LICENSE.txt)
endif()

block(SCOPE_FOR POLICIES VARIABLES)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
    set(ZSTD_BUILD_STATIC ON)
    set(ZSTD_BUILD_SHARED OFF)
    set(ZSTD_BUILD_PROGRAMS OFF)
    set(ZSTD_BUILD_TESTS OFF)
    set(ZSTD_BUILD_CONTRIB OFF)
    set(ZSTD_LEGACY_SUPPORT OFF)
    set(ZSTD_MULTITHREAD_SUPPORT OFF)
    set(CMAKE_SKIP_INSTALL_RULES ON)
    FetchContent_MakeAvailable(zstd)
endblock()
add_library(zstd::libzstd_static ALIAS libzstd_static)
if(NORI_INSTALL)
    FetchContent_GetProperties(zstd)
    nori_register_package_license("${zstd_SOURCE_DIR}/LICENSE" zstd-LICENSE.txt)
endif()

FetchContent_MakeAvailable(cgltf miniaudio stb_image)
if(NORI_INSTALL)
    nori_register_package_license("${cgltf_SOURCE_DIR}/LICENSE" cgltf-LICENSE.txt)
    FetchContent_MakeAvailable(miniaudio_license stb_image_license)
    nori_register_package_license("${miniaudio_license_SOURCE_DIR}/LICENSE" miniaudio-LICENSE.txt)
    nori_register_package_license("${stb_image_license_SOURCE_DIR}/LICENSE" stb-LICENSE.txt)
endif()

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
        set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
        set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
        set(gtest_force_shared_crt ON)
        set(INSTALL_GTEST OFF)
        FetchContent_MakeAvailable(googletest)
    endblock()
endif()
