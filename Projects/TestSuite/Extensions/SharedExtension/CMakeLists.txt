INCLUDE(${PROJECT_SOURCE_DIR}/CMake/Base.cmake)

SET(SOURCES
	SharedExtension.cpp
)

SET(HEADERS
)

SET(DEPENDENCIES
	Core
)

add_include(Projects/Core)
add_include(Projects/Utils)

build_shared_lib(Test_SharedExtension "")
