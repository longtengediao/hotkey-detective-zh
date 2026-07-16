cmake_minimum_required(VERSION 3.17)
project(Hook)
include(CMakePrintHelpers)
cmake_print_variables(PROJECT_BINARY_DIR)
add_definitions(-DDLL_COMPILE)

add_library(${PROJECT_NAME} SHARED
        src/HkdHook.cpp)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(HKD_HOOK_NAME "hook64")
else()
    set(HKD_HOOK_NAME "hook32")
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
        OUTPUT_NAME ${HKD_HOOK_NAME})

target_link_libraries(${PROJECT_NAME} HkdCommon Shlwapi)
target_include_directories(${PROJECT_NAME} PUBLIC include)
