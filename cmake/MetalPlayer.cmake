enable_language(OBJCXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(FLINT_PLAYER_SCENE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Shapes2D.flint" CACHE FILEPATH "Player startup scene")
get_filename_component(project_dir "${FLINT_PLAYER_SCENE}" DIRECTORY)
find_program(FLINT_GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
find_program(FLINT_CROSS spirv-cross HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
include(cmake/FlintCore.cmake)
add_executable(fshader tools/FShader.cpp)
target_link_libraries(fshader PRIVATE FlintCore)
target_compile_definitions(fshader PRIVATE FLINT_GLSLC="${FLINT_GLSLC}" FLINT_CROSS="${FLINT_CROSS}"
    FLINT_SHADER_PATH=L"${CMAKE_SOURCE_DIR}/shader")

add_executable(Player MACOSX_BUNDLE
    src/Presentation/Player/MetalPlayer.mm
    src/Domain/Math/Vector3.cpp src/Domain/Math/Matrix4x4.cpp
    src/Infrastructure/IO/SceneSerializer.cpp src/Infrastructure/IO/WorldDocument.cpp src/Domain/Scene/SceneData.cpp src/Domain/Scene/WorldTransforms.cpp src/Application/Scene/SceneProgram.cpp
    src/Presentation/Scene/Scene2D.cpp src/Presentation/Scene/DrawScene2D.cpp src/Presentation/Scene/SceneView.cpp
    src/Infrastructure/GL/Renderer2D.cpp src/Infrastructure/GL/Primitives.cpp src/Domain/Script/Assembly.cpp src/Infrastructure/Script/AssemblyLoader.cpp)
target_compile_options(Player PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(Player PRIVATE FlintCore "-framework Cocoa" "-framework Metal" "-framework MetalKit" "-framework QuartzCore")
include(cmake/PlayerShaders.cmake)
flint_player_shaders(Player Metal)

set(resources "$<TARGET_BUNDLE_CONTENT_DIR:Player>/Resources")
add_custom_target(PlayerAssets ALL
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${resources}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${metal_library}" "${resources}/Flint.metallib"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${FLINT_PLAYER_SCENE}" "${resources}/main.flint"
    DEPENDS MetalShaders "${FLINT_PLAYER_SCENE}" VERBATIM)
add_dependencies(Player PlayerAssets)
file(GLOB project_script CONFIGURE_DEPENDS "${project_dir}/Main.fscript")
option(FLINT_SCRIPT_AOT "Compile trusted Player scripts to native code" OFF)
include(cmake/FlintNative.cmake)
if(project_script)
    add_executable(fscript src/Presentation/Script/Entry.cpp src/Application/Script/Compiler.cpp src/Domain/Script/Graph/Graph.cpp src/Infrastructure/Script/Native.cpp src/Domain/Script/Assembly.cpp src/Infrastructure/Script/AssemblyLoader.cpp)
    target_link_libraries(fscript PRIVATE FlintCore)
endif()
if(FLINT_SCRIPT_AOT)
    flint_scene_aot(Player "${project_script}")
elseif(project_script)
    flint_player_assembly("${project_script}" "${resources}")
endif()
install(TARGETS Player BUNDLE DESTINATION . COMPONENT Player)
