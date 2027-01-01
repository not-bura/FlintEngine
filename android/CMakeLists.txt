cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES C CXX)

set(FLINT_HOST_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/../out/build/script-host/Release/fscript.exe"
    CACHE FILEPATH "Host FlintScript compiler")
if(NOT EXISTS "${FLINT_HOST_COMPILER}")
    message(FATAL_ERROR "Build fscript on the host first or run Setup.ps1 -Target Android -Build")
endif()
set(FLINT_PROJECT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/../projects/Android/Main.fscript" CACHE FILEPATH "Project script")
if(FLINT_PROJECT_SCRIPT)
    configure_file("${FLINT_PROJECT_SCRIPT}" Project.fscript COPYONLY)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/Project.fscript")
    set(module "${CMAKE_CURRENT_BINARY_DIR}/SceneNative.fassembly")
    set(native "${CMAKE_CURRENT_BINARY_DIR}/SceneNative.cpp")
    add_custom_command(OUTPUT "${native}"
        COMMAND "${FLINT_HOST_COMPILER}" build "${source}" "${module}"
        COMMAND "${FLINT_HOST_COMPILER}" scene-native "${module}" "${native}"
        DEPENDS "${FLINT_HOST_COMPILER}" "${source}" VERBATIM)
endif()

set(FLINT_HOST_SHADER "${CMAKE_CURRENT_SOURCE_DIR}/../out/build/script-host/Release/fshader.exe"
    CACHE FILEPATH "Host FShader compiler")
if(NOT EXISTS "${FLINT_HOST_SHADER}")
    message(FATAL_ERROR "Build fshader on the host or run Setup.ps1 -Target Android -Build")
endif()
set(shader_dir "${CMAKE_CURRENT_BINARY_DIR}/shader")
foreach(name IN ITEMS flat mesh)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/../shader/${name}.fshader")
    if(FLINT_SHADER_DIR)
        file(GLOB override CONFIGURE_DEPENDS "${FLINT_SHADER_DIR}/${name}.fshader")
        if(override)
            set(source "${override}")
        endif()
    endif()
    set(generated "${shader_dir}/${name}.vert.inc" "${shader_dir}/${name}.frag.inc")
    add_custom_command(OUTPUT ${generated}
        BYPRODUCTS "${shader_dir}/${name}.vert" "${shader_dir}/${name}.frag"
        COMMAND "${FLINT_HOST_SHADER}" gles "${source}" "${shader_dir}"
        DEPENDS "${FLINT_HOST_SHADER}" "${source}" VERBATIM)
    list(APPEND shader_headers ${generated})
endforeach()

set(glue "${ANDROID_NDK}/sources/android/native_app_glue")
include(../cmake/FlintCore.cmake)
add_library(flint SHARED
    ${shader_headers}
    "${glue}/android_native_app_glue.c"
    ../src/Domain/Math/Matrix4x4.cpp
    ../src/Domain/Math/Vector3.cpp
    ../src/Domain/Script/Assembly.cpp
    ../src/Infrastructure/Script/AssemblyLoader.cpp
    ../src/Application/Scene/SceneProgram.cpp
    ../src/Presentation/Scene/SceneView.cpp
    ../src/Infrastructure/GL/Primitives.cpp
    ../src/Infrastructure/IO/WorldDocument.cpp
    ../src/Infrastructure/IO/SceneSerializer.cpp
    ../src/Domain/Scene/SceneData.cpp
    ../src/Presentation/Scene/Scene2D.cpp
    ../src/Domain/Scene/WorldTransforms.cpp
    ../src/Presentation/AndroidEntry.cpp
    ../src/Presentation/Player/AndroidPlayer.cpp
    "${native}"
)
if(FLINT_PROJECT_SCRIPT)
    target_compile_definitions(flint PRIVATE FLINT_SCENE_AOT)
endif()
target_compile_features(flint PRIVATE cxx_std_20)
target_include_directories(flint PRIVATE "${glue}" "${shader_dir}")
target_link_libraries(flint PRIVATE FlintCore android log EGL GLESv3)
