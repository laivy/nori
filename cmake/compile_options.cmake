include_guard(GLOBAL)

if(MSVC)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,Release>:Embedded>")
endif()

# 내부 언어 및 컴파일러 설정
add_library(nori_compile_options INTERFACE)

target_compile_options(nori_compile_options INTERFACE
    "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/EHsc;/permissive-;/Zc:inline;/Zc:__cplusplus>"
    "$<$<OR:$<COMPILE_LANG_AND_ID:C,GNU>,$<COMPILE_LANG_AND_ID:CXX,GNU>>:-finput-charset=UTF-8;-fexec-charset=UTF-8>"
    "$<$<AND:$<OR:$<COMPILE_LANG_AND_ID:C,GNU>,$<COMPILE_LANG_AND_ID:CXX,GNU>>,$<CONFIG:Release>>:-g>"
)

if(WIN32)
    target_compile_definitions(nori_compile_options INTERFACE
        _UNICODE
        _WIN32_WINNT=0x0A00 # Windows 10 1803 이상
        UNICODE
        WIN32_LEAN_AND_MEAN
    )
endif()

target_link_options(nori_compile_options INTERFACE
    "$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<CONFIG:Release>>:/DEBUG:FULL;/INCREMENTAL:NO;/OPT:REF;/OPT:ICF>"
)

function(nori_configure_target target)
    target_compile_features("${target}" PUBLIC cxx_std_23)
    target_compile_options("${target}"
        PUBLIC
            $<$<OR:$<COMPILE_LANG_AND_ID:C,MSVC>,$<COMPILE_LANG_AND_ID:CXX,MSVC>>:/utf-8>
            $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/Zc:cmath>
        PRIVATE
            $<$<OR:$<COMPILE_LANG_AND_ID:C,MSVC>,$<COMPILE_LANG_AND_ID:CXX,MSVC>>:/W4>
            "$<$<OR:$<COMPILE_LANG_AND_ID:C,GNU>,$<COMPILE_LANG_AND_ID:CXX,GNU>>:-Wall;-Wextra;-Wpedantic;-Wno-missing-field-initializers>"
    )

    if(WIN32)
        target_compile_definitions("${target}" PUBLIC NOMINMAX)
    endif()

    target_link_libraries("${target}" PRIVATE
        "$<BUILD_LOCAL_INTERFACE:nori_compile_options>"
    )
    set_target_properties("${target}" PROPERTIES
        COMPILE_WARNING_AS_ERROR ON
        CXX_EXTENSIONS OFF
        CXX_SCAN_FOR_MODULES OFF
    )
endfunction()
