cmake_minimum_required(VERSION 3.16)

set(CMAKE_INSTALL_BINARY_DIR bin CACHE STRING "Installation subdirectory for compiled executables and shared libraries.")
set(CMAKE_INSTALL_LIBRARY_DIR lib CACHE STRING "Installation subdirectory for compiled static libraries.")
set(CMAKE_INSTALL_SOURCE_DIR include CACHE STRING "Installation subdirectory for source code.")
set(CMAKE_INSTALL_SCRIPT_DIR script CACHE STRING "Installation subdirectory for scripts.")

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
set(INSTALL_CONFIG_DIR ${CMAKE_INSTALL_LIBRARY_DIR}/cmake)
set(INSTALL_BINARY_DIR ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINARY_DIR})
set(INSTALL_SCRIPT_DIR ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_SCRIPT_DIR})

set(CARTOCROW_INSTALL_DIR "${CMAKE_INSTALL_SOURCE_DIR}/cartocrow")

project(cartocrow-set-visualization
	VERSION 0.0.1
	DESCRIPTION "CartoCrow Set Visualization"
	LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CartoCrow REQUIRED)

find_package(ogdf REQUIRED)

# Optional: HOLA (adaptagrams' libdialect) as an alternative support layout. Point these at the "cola" folder of an
# adaptagrams checkout that builds with MSVC, and at the folder with its built static libraries.
set(ADAPTAGRAMS_INCLUDE_DIR "" CACHE PATH "The cola folder of an adaptagrams checkout (enables the HOLA layout)")
set(ADAPTAGRAMS_LIBRARY_DIR "" CACHE PATH "Folder with the built adaptagrams libraries dialect, cola, avoid, vpsc and topology")
if (ADAPTAGRAMS_INCLUDE_DIR AND ADAPTAGRAMS_LIBRARY_DIR)
	add_library(adaptagrams INTERFACE)
	target_include_directories(adaptagrams INTERFACE ${ADAPTAGRAMS_INCLUDE_DIR})
	foreach (component dialect cola avoid vpsc topology)
		find_library(ADAPTAGRAMS_${component}_LIBRARY NAMES ${component} PATHS ${ADAPTAGRAMS_LIBRARY_DIR} NO_DEFAULT_PATH REQUIRED)
		target_link_libraries(adaptagrams INTERFACE ${ADAPTAGRAMS_${component}_LIBRARY})
	endforeach ()
	# The libraries are built with these definitions; LIBAVOID_EXPORTS keeps libavoid's headers from expecting a DLL.
	target_compile_definitions(adaptagrams INTERFACE HAVE_HOLA LIBAVOID_EXPORTS NOMINMAX)
	message(STATUS "HOLA layout enabled with adaptagrams from ${ADAPTAGRAMS_LIBRARY_DIR}")
endif ()

if (NOT EMSCRIPTEN)
	# Let CMake automatically handle Qt's "Meta-Object Compiler" preprocessor
	set(CMAKE_AUTOMOC ON)
endif()

# All source files should use include paths relative to the source root
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

include_directories(${CavalierContours_INCLUDE_DIR})

add_subdirectory(library)
if (NOT EMSCRIPTEN)
	add_subdirectory(frontend)
	add_subdirectory(demos)
	add_subdirectory(test)
endif()
