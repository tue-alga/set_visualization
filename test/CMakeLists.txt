set(TEST_SOURCES
	something.cpp
)

add_executable(template_test template_test.cpp ${TEST_SOURCES})
target_link_libraries(template_test template_module)
