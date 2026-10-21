set(TEST_SOURCES
)

add_executable(template_test template_test.cpp ${TEST_SOURCES})
target_link_libraries(template_test set_visualization)
