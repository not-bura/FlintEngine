set(vulkan "${CMAKE_CURRENT_SOURCE_DIR}/External/Vulkan/1.4.370.0")
foreach(file IN ITEMS Bin/glslc.exe Include/vulkan/vulkan.hpp Lib/vulkan-1.lib)
    if(NOT EXISTS "${vulkan}/${file}")
        message(FATAL_ERROR "Missing ${vulkan}/${file}. Run ./Setup.ps1 -Target Windows first.")
    endif()
endforeach()

add_library(FlintRendering STATIC
    src/Infrastructure/GL/ObjMesh.cpp
    src/Infrastructure/GL/Primitives.cpp
    src/Infrastructure/GL/Renderer2D.cpp
    src/Infrastructure/GL/StreamingScene.cpp
    src/Infrastructure/GL/Vulkan/GL.cpp
    src/Infrastructure/GL/Vulkan/RenderContext.cpp
)
flint_headers(FlintRendering Infrastructure/GL)
target_include_directories(FlintRendering PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/shader/$<CONFIG>" "${vulkan}/Include")
target_link_libraries(FlintRendering PUBLIC FlintDomain PRIVATE "${vulkan}/Lib/vulkan-1.lib")
set_target_properties(FlintRendering PROPERTIES FOLDER "Libraries/Infrastructure")

set(shaders
    shader/bloom.frag
    shader/composite.frag
    shader/composite.vert
    shader/cornell.comp
    shader/cull.comp
    shader/flat.frag
    shader/flat.vert
    shader/mask2d.vert
    shader/mask2d.frag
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
target_sources(FlintRendering PRIVATE ${shaders} ${shader_includes})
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
    list(APPEND shader_outputs "${output}")
endforeach()
add_custom_target(FlintShaders DEPENDS ${shader_outputs})
set_target_properties(FlintShaders PROPERTIES FOLDER "Libraries/Infrastructure")
add_dependencies(FlintRendering FlintShaders)
