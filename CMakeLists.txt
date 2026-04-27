cmake_minimum_required(VERSION 3.10)
project(FishSurvivalGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)

add_executable(FishSurvivalGame
    src/main.cpp
)

target_include_directories(FishSurvivalGame PRIVATE ${GLUT_INCLUDE_DIRS})

target_link_libraries(FishSurvivalGame PRIVATE ${OPENGL_LIBRARIES} ${GLUT_LIBRARIES})

if (WIN32)
    target_link_libraries(FishSurvivalGame PRIVATE opengl32 glu32)
endif()
