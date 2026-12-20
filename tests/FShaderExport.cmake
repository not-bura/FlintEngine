include("${CMAKE_CURRENT_LIST_DIR}/../cmake/ExportShaders.cmake")

function(expect file text)
    file(READ "${OUTPUT}/${file}" source)
    string(FIND "${source}" "${text}" position)
    if(position LESS 0)
        message(FATAL_ERROR "${file} missing ${text}")
    endif()
endfunction()

foreach(name IN ITEMS flat mesh)
    expect("directx/${name}.vert.hlsl" "SV_Position")
    expect("directx/${name}.frag.hlsl" "SV_Target0")
    expect("opengl/${name}.vert.glsl" "#version 450")
    expect("opengl/${name}.vert.glsl" "gl_Position.z = 2.0 * gl_Position.z - gl_Position.w")
    expect("opengl/${name}.frag.glsl" "layout(location = 0) out vec4 pixel")
    expect("metal/${name}.vert.metal" "vertex flint_${name}_vert_out flint_${name}_vert(")
    expect("metal/${name}.frag.metal" "fragment flint_${name}_frag_out flint_${name}_frag(")
    expect("metal/${name}.vert.metal" "[[attribute(0)]]")
    expect("metal/${name}.frag.metal" "[[color(0)]]")
endforeach()
expect("opengl/flat.vert.glsl" "layout(std140) uniform Parameters")
expect("directx/mesh.frag.hlsl" "nointerpolation float3 surface")
expect("metal/mesh.frag.metal" "[[user(locn3), flat]]")
expect("metal/mesh.vert.metal" "[[user(locn3)]]")

# Player uses screen-space 2D and camera-space 3D batches instead of Vulkan scene descriptor sets.
foreach(target IN ITEMS directx opengl metal)
    foreach(name IN ITEMS flat mesh)
        execute_process(COMMAND "${TOOL}" ${target} "${CMAKE_CURRENT_LIST_DIR}/../shader/${name}.fshader"
                        "${OUTPUT}/player" --player COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
endforeach()
expect("player/mesh.vert.hlsl" "cbuffer Parameters")
expect("player/mesh.vert.glsl" "layout(std140) uniform Parameters")
expect("player/mesh.vert.metal" "constant Parameters&")
expect("player/flat.vert.metal" "[[buffer(0)]]")
expect("player/mesh.frag.metal" "[[color(0)]]")
expect("player/flat.frag.hlsl" "SV_Target0")
expect("player/mesh.frag.glsl" "#version 450")
foreach(name IN ITEMS flat mesh)
    foreach(stage IN ITEMS vert frag)
        file(READ "${OUTPUT}/player/${name}.${stage}.dxbc" magic LIMIT 4 HEX)
        if(NOT magic STREQUAL "44584243")
            message(FATAL_ERROR "Invalid DXBC for ${name}.${stage}")
        endif()
    endforeach()
endforeach()

# A bad project override must stop the build before packaging an executable.
file(WRITE "${OUTPUT}/broken.fshader" [=[fshader 1
input 0 vec2 position
output 0 vec4 pixel
@vertex
void main() { gl_Position = vec4(position, 0, 1); }
@fragment
void main() { pixel = missingColor; }
]=])
foreach(target IN ITEMS directx opengl metal)
    execute_process(COMMAND "${TOOL}" ${target} "${OUTPUT}/broken.fshader" "${OUTPUT}/invalid" --player
                    RESULT_VARIABLE status ERROR_VARIABLE error)
    if(status EQUAL 0 OR NOT error MATCHES "missingColor")
        message(FATAL_ERROR "${target} did not report the invalid fragment: ${error}")
    endif()
endforeach()
