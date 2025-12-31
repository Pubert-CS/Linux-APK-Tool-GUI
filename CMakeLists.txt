cmake_minimum_required(VERSION 3.16)
project(LinuxAPKToolGUI)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)


add_executable(${PROJECT_NAME}
    src/main.cpp

    extern/imgui/imgui.cpp
    extern/imgui/imgui_draw.cpp
    extern/imgui/imgui_tables.cpp
    extern/imgui/imgui_widgets.cpp
    extern/imgui/backends/imgui_impl_glfw.cpp
    extern/imgui/backends/imgui_impl_opengl3.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    extern/imgui
    extern/imgui/backends
)

target_link_libraries(${PROJECT_NAME}
    OpenGL::GL
    glfw
)
