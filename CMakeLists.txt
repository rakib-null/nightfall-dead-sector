cmake_minimum_required(VERSION 3.10)
project(HorrorZombieFPS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)

add_executable(horror_fps
    main.cpp
    audio.h
    textures.h
    levels.h
    weapons.h
    zombies.h
)

target_include_directories(horror_fps PRIVATE ${OPENGL_INCLUDE_DIR} ${GLUT_INCLUDE_DIR})

if(WIN32)
    target_compile_definitions(horror_fps PRIVATE FREEGLUT_STATIC)
    target_link_libraries(horror_fps PRIVATE ${GLUT_LIBRARIES} ${OPENGL_LIBRARIES} winmm gdi32)
else()
    target_link_libraries(horror_fps PRIVATE ${GLUT_LIBRARIES} ${OPENGL_LIBRARIES} m)
endif()
