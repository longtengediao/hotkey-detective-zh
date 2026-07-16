cmake_minimum_required(VERSION 3.17)
project(HkdHelper)

add_executable(${PROJECT_NAME} WIN32
        src/main.cpp)

set_target_properties(${PROJECT_NAME} PROPERTIES
        OUTPUT_NAME "HkdHelper32")

target_link_libraries(${PROJECT_NAME} PUBLIC
        HkdCommon
        Hook)

target_include_directories(${PROJECT_NAME} PUBLIC
        include
        ${CMAKE_SOURCE_DIR}/hook/include)
