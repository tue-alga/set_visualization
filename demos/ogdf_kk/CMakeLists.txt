set(SOURCES
    ogdf_kk.cpp
)

add_executable(ogdf_kk_demo ${SOURCES})
target_link_libraries(ogdf_kk_demo 
    PUBLIC 
    cartocrow::core
    cartocrow::renderer
    OGDF
    set_visualization
)

install(TARGETS ogdf_kk_demo DESTINATION ${INSTALL_BINARY_DIR})

set(CMAKE_AUTOMOC ON)
