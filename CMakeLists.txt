cmake_minimum_required(VERSION 4.5)

project(nori VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
include(${PROJECT_SOURCE_DIR}/cmake/compile_options.cmake)

option(NORI_ENABLE_IMGUI "Enable Dear ImGui integration for nori graphics." OFF)
option(NORI_BUILD_CLI "Build nori command line tool." OFF)

option(NORI_BUILD_TESTS "Build nori tests." ${PROJECT_IS_TOP_LEVEL})
option(NORI_INSTALL "Install nori libraries and package metadata." OFF)

if(NORI_ENABLE_IMGUI AND NOT WIN32)
    message(FATAL_ERROR "Dear ImGui integration is only supported on Windows.")
endif()

include(${PROJECT_SOURCE_DIR}/cmake/dependencies.cmake)

if(WIN32)
    include(${PROJECT_SOURCE_DIR}/cmake/shaders.cmake)
endif()

add_subdirectory(src)

if(NORI_BUILD_CLI)
    add_subdirectory(tools/cli)
endif()

if(NORI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(NORI_INSTALL)
    include(${PROJECT_SOURCE_DIR}/cmake/package.cmake)
endif()
