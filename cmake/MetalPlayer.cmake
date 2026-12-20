enable_language(OBJCXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 20)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(FLINT_PLAYER_SCENE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Shapes2D.flint" CACHE FILEPATH "Player startup scene")
get_filename_component(project_dir "${FLINT_PLAYER_SCENE}" DIRECTORY)
find_program(FLINT_GLSLC glslc HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
find_program(FLINT_CROSS spirv-cross HINTS "$ENV{VULKAN_SDK}/bin" REQUIRED)
add_executable(fshader tools/FShader.cpp)
target_include_directories(fshader PRIVATE src)
target_compile_definitions(fshader PRIVATE FLINT_GLSLC="${FLINT_GLSLC}" FLINT_CROSS="${FLINT_CROSS}"
    FLINT_SHADER_PATH=L"${CMAKE_SOURCE_DIR}/shader")

add_executable(Player MACOSX_BUNDLE
    src/Presentation/Player/MetalPlayer.mm
    src/Domain/Math/Vector3.cpp src/Domain/Math/Matrix4x4.cpp src/Domain/UTF8/UTF8Text.cpp
    src/Runtime/SceneData.cpp src/Runtime/WorldTransforms.cpp src/Runtime/SceneProgram.cpp
    src/Runtime/Scene2D.cpp src/Runtime/DrawScene2D.cpp src/Presentation/Scene/SceneView.cpp
    src/Infrastructure/GL/Renderer2D.cpp src/Infrastructure/GL/Primitives.cpp src/Script/Assembly.cpp)
target_include_directories(Player PRIVATE src)
target_compile_options(Player PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(Player PRIVATE "-framework Cocoa" "-framework Metal" "-framework MetalKit" "-framework QuartzCore")
include(cmake/PlayerShaders.cmake)
flint_player_shaders(Player Metal)

set(resources "$<TARGET_BUNDLE_CONTENT_DIR:Player>/Resources")
add_custom_target(PlayerAssets ALL
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${resources}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${metal_library}" "${resources}/Flint.metallib"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${FLINT_PLAYER_SCENE}" "${resources}/main.flint"
    DEPENDS MetalShaders "${FLINT_PLAYER_SCENE}" VERBATIM)
add_dependencies(Player PlayerAssets)
file(GLOB game_script CONFIGURE_DEPENDS "${project_dir}/Game.fscript")
if(game_script)
    add_executable(fscript src/Script/Compiler.cpp src/Script/Graph.cpp src/Script/Native.cpp src/Script/Assembly.cpp)
    target_include_directories(fscript PRIVATE src)
    add_custom_target(PlayerProgram
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${resources}"
        COMMAND fscript build "${game_script}" "${resources}/Game.fassembly"
        DEPENDS fscript "${game_script}" VERBATIM)
    add_dependencies(Player PlayerProgram)
    target_compile_definitions(Player PRIVATE FLINT_PLAYER_ASSEMBLY)
endif()
install(TARGETS Player BUNDLE DESTINATION . COMPONENT Player)
