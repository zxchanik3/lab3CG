cmake_minimum_required(VERSION 3.20)
project(lab3)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)

# 1. GLFW (вікно та ввід)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
)

# 2. GLM (математика матриць і векторів)
FetchContent_Declare(
        glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG 1.0.1
)

# 3. stb_image (завантаження текстур)
FetchContent_Declare(
        stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG master
)

# 4. tinyobjloader (завантаження .obj моделей з Blender)
FetchContent_Declare(
        tinyobjloader
        GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
        GIT_TAG v2.0.0rc13
)

FetchContent_MakeAvailable(glfw glm stb tinyobjloader)

# Збірка GLAD
add_library(glad STATIC src/glad.c)
target_include_directories(glad PUBLIC include)

# Основний виконуваний файл
add_executable(lab3 main.cpp)

target_include_directories(lab3 PRIVATE
        ${stb_SOURCE_DIR}
        ${tinyobjloader_SOURCE_DIR}
)

target_link_libraries(lab3 PRIVATE
        glfw
        glad
        glm::glm
        opengl32
)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/models DESTINATION ${CMAKE_CURRENT_BINARY_DIR})