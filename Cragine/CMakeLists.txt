project(Cragine)

find_package(Vulkan REQUIRED COMPONENTS volk shaderc_combined)
find_package(VulkanMemoryAllocator REQUIRED)

# Source files
file(GLOB_RECURSE ENGINE_SRC CMAKE_CONFIGURE_DEPENDS
    include/*.cpp
    include/*/*.cpp
    include/*.h
    include/*/*.h
    include/*/*/*.h
)

add_library(Cragine STATIC ${ENGINE_SRC})

TARGET_COMPILE_DEFINITIONS(
    Cragine
    PUBLIC GLFW_EXPOSE_NATIVE_WAYLAND
    RESOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../assets"
)



# Add spdlog include dir
target_include_directories(
    Cragine
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/Boost/pfr/include
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/spdlog/include
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/vma/include
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/tiny_obj_loader
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/image_loader
)

add_subdirectory(deps/glm)
add_subdirectory(deps/glfw)

TARGET_COMPILE_DEFINITIONS(
    Cragine
    PUBLIC
    GLFW_EXPOSE_NATIVE_WAYLAND
    GLFW_INCLUDE_VULKAN
    VK_NO_PROTOTYPES
)

# Link glfw to your Engine library
target_link_libraries(
    Cragine PUBLIC
    Vulkan::Vulkan
    Vulkan::shaderc_combined
    SPIRV-Tools-opt
    SPIRV-Tools
    glslang
    glfw
    glm::glm
)
