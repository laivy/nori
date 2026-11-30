add_library(nori_math STATIC)
add_library(nori::math ALIAS nori_math)

target_sources(nori_math
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/math.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/matrix.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/quaternion.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/transform.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/math/vector.hpp
    PRIVATE
        quaternion.cpp
        transform.cpp
        vector.cpp
)

nori_configure_target(nori_math)
set_target_properties(nori_math PROPERTIES EXPORT_NAME math)
