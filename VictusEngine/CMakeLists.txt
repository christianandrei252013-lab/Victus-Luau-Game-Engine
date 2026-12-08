cmake_minimum_required(VERSION 3.20)

project(VictusEngine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static MSVC runtime so VictusEngine.exe has no runtime DLL dependencies.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Build every dependency as a static library. Must be set before FetchContent.
set(BUILD_SHARED_LIBS OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---------------------------------------------------------------------------
# GLFW 3.4
# ---------------------------------------------------------------------------
set(GLFW_BUILD_DOCS OFF)
set(GLFW_BUILD_TESTS OFF)
set(GLFW_BUILD_EXAMPLES OFF)
set(GLFW_INSTALL OFF)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glfw)

# ---------------------------------------------------------------------------
# GLAD 2.0.8 (OpenGL 4.6 Core). Requires Python 3 at configure time, since
# glad 2 generates its loader with the glad2 Python package.
# ---------------------------------------------------------------------------
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v2.0.8
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR cmake
)
FetchContent_MakeAvailable(glad)

if(NOT COMMAND glad_add_library)
    if(EXISTS "${glad_SOURCE_DIR}/glad.cmake")
        include("${glad_SOURCE_DIR}/glad.cmake")
    else()
        include("${glad_SOURCE_DIR}/cmake/glad.cmake")
    endif()
endif()

glad_add_library(glad_gl_core_46 REPRODUCIBLE API gl:core=4.6)

# ---------------------------------------------------------------------------
# GLM 1.0.1
# ---------------------------------------------------------------------------
set(GLM_BUILD_TESTS OFF)
set(GLM_ENABLE_CXX_20 ON)

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glm)

# ---------------------------------------------------------------------------
# nlohmann/json 3.11.3
# ---------------------------------------------------------------------------
set(JSON_BuildTests OFF)
set(JSON_Install OFF)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# ---------------------------------------------------------------------------
# Dear ImGui (docking branch). ImGui has no CMake project, so we compile the
# core sources and the GLFW + OpenGL3 backends ourselves.
# ---------------------------------------------------------------------------
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG docking
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC glfw opengl32)

# ---------------------------------------------------------------------------
# ImGuizmo (master)
# ---------------------------------------------------------------------------
FetchContent_Declare(
    imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imguizmo)

add_library(imguizmo STATIC
    ${imguizmo_SOURCE_DIR}/ImGuizmo.cpp
)
target_include_directories(imguizmo PUBLIC ${imguizmo_SOURCE_DIR})
target_link_libraries(imguizmo PUBLIC imgui)

# ---------------------------------------------------------------------------
# VictusEngine executable: glob all sources and headers under src/
# ---------------------------------------------------------------------------
file(GLOB_RECURSE VICTUS_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
)

add_executable(VictusEngine ${VICTUS_SOURCES})

# Executable icon (File Explorer, taskbar, shortcuts).
if(WIN32)
    target_sources(VictusEngine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/assets/VictusEngine.rc")
endif()

set_target_properties(VictusEngine PROPERTIES
    OUTPUT_NAME "VictusEngine"
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)

target_include_directories(VictusEngine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(VictusEngine PRIVATE
    glad_gl_core_46
    glfw
    glm::glm
    nlohmann_json::nlohmann_json
    imgui
    imguizmo
    opengl32
    gdi32
    user32
    shell32
    comdlg32
)

if(MSVC)
    target_compile_options(VictusEngine PRIVATE /utf-8 /MP)
    target_compile_definitions(VictusEngine PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT VictusEngine)
endif()
