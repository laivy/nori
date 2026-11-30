cmake_minimum_required(VERSION 4.2)

project(nori_package_test LANGUAGES CXX)

find_package(nori REQUIRED)

add_executable(nori_package_test)
target_sources(nori_package_test PRIVATE main.cpp)
target_compile_definitions(nori_package_test PRIVATE
    NORI_TEST_SHADER_PATH="${CMAKE_CURRENT_SOURCE_DIR}/../asset/shader/sample.vs.hlsl"
)
target_link_libraries(nori_package_test PRIVATE nori::nori)

enable_testing()
add_test(NAME nori_package_test COMMAND nori_package_test)
set_tests_properties(nori_package_test PROPERTIES
    ENVIRONMENT "NORI_DXC_PATH=${CMAKE_CURRENT_BINARY_DIR}/missing-dxc/library"
)

if(WIN32)
    find_package(nori REQUIRED COMPONENTS imgui)
    add_executable(nori_package_imgui_test)
    target_sources(nori_package_imgui_test PRIVATE imgui.cpp)
    target_link_libraries(nori_package_imgui_test PRIVATE nori::graphics::imgui)
    add_test(NAME nori_package_imgui_test COMMAND nori_package_imgui_test)
endif()
