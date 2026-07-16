cmake_minimum_required(VERSION 3.17)
project(hotkey_detective)

set(CMAKE_CXX_STANDARD 17)

# This option will terminate all strings in the resources with proper null
# characters.
set(CMAKE_RC_FLAGS "/n")

add_compile_definitions(UNICODE _UNICODE)

add_subdirectory(common)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_subdirectory(hook)
    add_subdirectory(detective)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    add_subdirectory(hook)
    add_subdirectory(helper)
endif()

add_subdirectory(tester)
