set(SOURCES
	text_object.cpp
	read_csv.cpp
	comed.cpp
	ogdf_helpers.cpp
	helpers.cpp
)
set(HEADERS
	drawable_object.h
	set_system.h
	text_object.h
	read_csv.h
	comed.h
	ogdf_helpers.h
	helpers.h
	set_system_graph.h
	set_system_graph_support.h
	set_system_graph_kelp_painting.h
	set_system_graph_simple_painting.h
)

add_library(set_visualization ${SOURCES})
target_link_libraries(set_visualization
	PUBLIC
	cartocrow::core
	cartocrow::renderer
	cartocrow::circle_segment_helpers
	OGDF
)
if (TARGET adaptagrams)
	target_link_libraries(set_visualization PUBLIC adaptagrams)
endif ()

install(FILES ${HEADERS} DESTINATION ${CARTOCROW_INSTALL_DIR}/set_visualization)
