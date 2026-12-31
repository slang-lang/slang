INCLUDE(${PROJECT_SOURCE_DIR}/CMake/Base.cmake)

SET(SOURCES
    Fixture.cpp
    ExtensionsTest.cpp
)

SET(HEADERS
    Fixture.h
    ExtensionsTest.h
)

SET(DEPENDENCIES
	Core
)

add_include(Projects/Core)
add_include(Projects/Extensions)
add_include(Projects/TestSuite)
add_include(Projects/Utils)

build_static_lib(Test_Extensions "")

# a real extension, which contains its own copy of the core
if( UNIX )
	ADD_SUBDIRECTORY(SharedExtension)

	add_dependencies(Test_Extensions Test_SharedExtension)
	target_compile_definitions(Test_Extensions PRIVATE TEST_SHARED_EXTENSION="$<TARGET_FILE:Test_SharedExtension>")
endif()

