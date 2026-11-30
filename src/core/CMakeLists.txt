add_library(nori_core STATIC)
add_library(nori::core ALIAS nori_core)

target_sources(nori_core
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${PROJECT_SOURCE_DIR}/include
        FILES
            ${PROJECT_SOURCE_DIR}/include/nori/core.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/abort.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/delegate.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/encoding.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/endian.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/handle.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/hash.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/multicast_delegate.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/rtti.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/slot_map.hpp
            ${PROJECT_SOURCE_DIR}/include/nori/core/timer.hpp
    PRIVATE
        abort.cpp
        encoding.cpp
        timer.cpp
)

nori_configure_target(nori_core)
set_target_properties(nori_core PROPERTIES EXPORT_NAME core)
