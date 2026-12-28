include_guard(GLOBAL)

if(MSVC)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,Release,RelWithDebInfo>:Embedded>")
endif()

function(nori_configure_target target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "NO_WARNINGS" "" "")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "Unexpected arguments passed to nori_configure_target(${target}): ${arg_UNPARSED_ARGUMENTS}")
    endif()

    if(arg_NO_WARNINGS)
        set(msvc_warnings /W0)
        set(gnu_warnings -w)
    else()
        set(msvc_warnings /W4)
        set(gnu_warnings -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
    endif()

    target_compile_features("${target}" PUBLIC cxx_std_23)

    if(WIN32)
        target_compile_definitions("${target}"
            PUBLIC NOMINMAX
            PRIVATE _UNICODE _WIN32_WINNT=0x0A00 UNICODE WIN32_LEAN_AND_MEAN
        )
    endif()

    target_compile_options("${target}" PUBLIC
        $<$<OR:$<COMPILE_LANG_AND_ID:C,MSVC>,$<COMPILE_LANG_AND_ID:CXX,MSVC>>:/utf-8>
        $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:cmath>
    )
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options("${target}" PRIVATE
            ${msvc_warnings}
            "$<$<COMPILE_LANGUAGE:CXX>:/permissive-;/Zc:inline;/Zc:__cplusplus>"
        )
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options("${target}" PRIVATE
            ${gnu_warnings}
            -finput-charset=UTF-8 -fexec-charset=UTF-8
            $<$<CONFIG:Release>:-g>
        )
    endif()

    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_link_options("${target}" PRIVATE
            "$<$<CONFIG:Release>:/DEBUG:FULL;/OPT:REF;/OPT:ICF>"
        )
    endif()

    set_target_properties("${target}" PROPERTIES
        CXX_EXTENSIONS OFF
        CXX_SCAN_FOR_MODULES OFF
    )
    if(arg_NO_WARNINGS)
        set_target_properties("${target}" PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
    endif()
endfunction()
