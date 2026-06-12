set(SOURCES
	something.cpp
)
set(HEADERS
	something.h
)

add_library(template_module ${SOURCES})
target_link_libraries(template_module
	PUBLIC
	cartocrow::core
)

#cartocrow_install_module(template_module)
install(FILES ${HEADERS} DESTINATION ${CARTOCROW_INSTALL_DIR}/template_module)
