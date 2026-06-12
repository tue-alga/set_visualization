set(SOURCES
    frontend.cpp
)

add_executable(template_frontend ${SOURCES})
target_link_libraries(template_frontend template_module)

install(TARGETS template_frontend DESTINATION ${INSTALL_BINARY_DIR})
