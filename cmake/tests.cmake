include_guard(GLOBAL)

function(nori_add_test target library labels)
    cmake_parse_arguments(PARSE_ARGV 3 test "" "" "SOURCES;COMPILE_DEFINITIONS;LIBRARIES;TARGET_PROPERTIES;PROPERTIES")
    if(test_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "Unexpected arguments passed to nori_add_test(${target}): ${test_UNPARSED_ARGUMENTS}")
    endif()
    if(test_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Missing values for keywords in nori_add_test(${target}): ${test_KEYWORDS_MISSING_VALUES}")
    endif()

    if(test_SOURCES)
        add_executable(${target} ${test_SOURCES})
    elseif(NOT TARGET ${target})
        message(FATAL_ERROR "nori_add_test(${target}) requires SOURCES or an existing executable target.")
    endif()

    nori_configure_target(${target})

    if(test_COMPILE_DEFINITIONS)
        target_compile_definitions(${target} PRIVATE ${test_COMPILE_DEFINITIONS})
    endif()

    target_link_libraries(${target} PRIVATE ${library} GTest::gtest_main ${test_LIBRARIES})

    if(test_TARGET_PROPERTIES)
        set_target_properties(${target} PROPERTIES ${test_TARGET_PROPERTIES})
    endif()

    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS "${labels}" ${test_PROPERTIES})
endfunction()
