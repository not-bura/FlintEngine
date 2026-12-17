cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use Windows x64 for this target. For Android use android/CMakeLists.txt via Gradle.")
endif()

set(vulkan "${CMAKE_CURRENT_SOURCE_DIR}/External/Vulkan/1.4.370.0")
foreach(file IN ITEMS Bin/glslc.exe Include/vulkan/vulkan.hpp Lib/vulkan-1.lib)
    if(NOT EXISTS "${vulkan}/${file}")
        message(FATAL_ERROR "Missing ${vulkan}/${file}. Run ./Setup.ps1 -Target Windows first.")
    endif()
endforeach()

set(sources
    src/Domain/Collections/Query.cpp
    src/Domain/Math/Matrix4x4.cpp
    src/Domain/Math/Vector2.cpp
    src/Domain/Math/Vector3.cpp
    src/Domain/Math/Vector4.cpp
    src/Domain/UTF16/UTF16.cpp
    src/Domain/UTF8/UTF8Char.cpp
    src/Domain/UTF8/UTF8Memory.cpp
    src/Domain/UTF8/UTF8String.cpp
    src/Domain/UTF8/UTF8StringBuilder.cpp
    src/Infrastructure/Allocator/OSAllocator.cpp
    src/Infrastructure/GL/ObjMesh.cpp
    src/Infrastructure/GL/Primitives.cpp
    src/Infrastructure/GL/Renderer2D.cpp
    src/Infrastructure/GL/StreamingScene.cpp
    src/Infrastructure/GL/Vulkan/GL.cpp
    src/Infrastructure/GL/Vulkan/RenderContext.cpp
    src/Infrastructure/IO/Timer.cpp
    src/Infrastructure/VM/Stack.cpp
    src/Infrastructure/VM/VM.cpp
    src/Infrastructure/VM/VMCompiler.cpp
    src/Presentation/CUI.cpp
    src/Presentation/Entry.cpp
    src/Presentation/Window.cpp
    src/Samples/CornellSample.cpp
    src/Samples/MeshSamples.cpp
    src/Samples/SampleApplication.cpp
    src/Samples/SampleControls.cpp
    src/Samples/Shapes2D.cpp
    src/Samples/StudioSample.cpp
    src/Samples/TerrainDemo.cpp
)
file(GLOB_RECURSE headers CONFIGURE_DEPENDS "src/*.h" "src/*.hpp")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${sources} ${headers})
add_executable(FlintEngine WIN32
    ${sources}
    ${headers}
    debug.natvis
    $<$<CONFIG:Debug>:tests/RenderingTypes.cpp>
)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT FlintEngine)
set_property(TARGET FlintEngine PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(FlintEngine PRIVATE cxx_std_20)
target_compile_definitions(FlintEngine PRIVATE _CONSOLE)
target_include_directories(FlintEngine PRIVATE src "${vulkan}/Include" "${CMAKE_CURRENT_BINARY_DIR}/shader/$<CONFIG>")
target_link_libraries(FlintEngine PRIVATE "${vulkan}/Lib/vulkan-1.lib")
if(MSVC)
    target_compile_options(FlintEngine PRIVATE /utf-8 /permissive- /sdl)
    if(CMAKE_GENERATOR MATCHES "Visual Studio")
        target_compile_options(FlintEngine PRIVATE /MP)
    endif()
endif()

set(shaders
    shader/bloom.frag
    shader/composite.frag
    shader/composite.vert
    shader/cornell.comp
    shader/cull.comp
    shader/flat.frag
    shader/flat.vert
    shader/focus.comp
    shader/focus.frag
    shader/geometry.frag
    shader/geometryTexture.frag
    shader/ink.frag
    shader/lighting.frag
    shader/mask.frag
    shader/mesh.frag
    shader/mesh.vert
    shader/opaque.frag
    shader/resolve.frag
    shader/shadow.vert
    shader/soften.comp
    shader/ssao.frag
    shader/vignette.frag
)
file(GLOB shader_includes CONFIGURE_DEPENDS "shader/*.glsl")
target_sources(FlintEngine PRIVATE ${shaders} ${shader_includes})
source_group("shader" FILES ${shaders} ${shader_includes})
foreach(shader IN LISTS shaders)
    get_filename_component(name "${shader}" NAME)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/shader/$<CONFIG>/${name}.inc")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shader/$<CONFIG>"
        COMMAND "${vulkan}/Bin/glslc.exe" "$<IF:$<CONFIG:Debug>,-DFLINT_DEBUG=1,-O>"
                -mfmt=c "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" -o "${output}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" "${vulkan}/Bin/glslc.exe"
                ${shader_includes}
        VERBATIM
    )
    target_sources(FlintEngine PRIVATE "${output}")
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(WindowSmoke
        tests/WindowSmoke.cpp
        src/Presentation/Window.cpp
        src/Domain/UTF8/UTF8Char.cpp
        src/Domain/UTF8/UTF8String.cpp
    )
    target_include_directories(WindowSmoke PRIVATE src)
    target_compile_features(WindowSmoke PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(WindowSmoke PRIVATE /utf-8)
    endif()
    add_test(NAME WindowSmoke COMMAND WindowSmoke)
    set_tests_properties(WindowSmoke PROPERTIES TIMEOUT 15)
endif()
