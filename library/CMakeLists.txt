set(SOURCES
	text_object.cpp
	read_csv.cpp
	comed.cpp
)
set(HEADERS
	drawable_object.h
	set_system.h
	text_object.h
	read_csv.h
	comed.h
)

add_library(set_visualization ${SOURCES})
target_link_libraries(set_visualization
	PUBLIC
	cartocrow::core
	cartocrow::renderer
	cartocrow::circle_segment_helpers
)

install(FILES ${HEADERS} DESTINATION ${CARTOCROW_INSTALL_DIR}/set_visualization)
