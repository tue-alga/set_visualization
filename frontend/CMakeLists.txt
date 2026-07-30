set(SOURCES
    frontend.cpp
)

add_executable(frontend ${SOURCES})
target_link_libraries(frontend 
    PUBLIC 
    set_visualization
    OGDF
    cartocrow::widgets
)

install(TARGETS frontend DESTINATION ${INSTALL_BINARY_DIR})

set(CMAKE_AUTOMOC ON)
