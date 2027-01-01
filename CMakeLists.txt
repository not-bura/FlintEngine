cmake_minimum_required(VERSION 3.22)
if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "Visual Studio configurations" FORCE)
endif()
project(FlintEngine LANGUAGES CXX)

if(APPLE)
    include(cmake/MetalPlayer.cmake)
    return()
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use Windows x64 for this target. For Android use android/CMakeLists.txt via Gradle.")
endif()

option(FLINT_BUILD_SAMPLES "Build the standalone Vulkan sample application" OFF)
option(FLINT_BUILD_PLAYER "Build a standalone player" OFF)
set(FLINT_GRAPHICS_API "Vulkan" CACHE STRING "Windows Player graphics API")
set_property(CACHE FLINT_GRAPHICS_API PROPERTY STRINGS Vulkan DirectX OpenGL)
if(FLINT_BUILD_PLAYER)
    set(FLINT_PLAYER_SCENE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Shapes2D.flint" CACHE FILEPATH "Player startup scene")
    get_filename_component(project_dir "${FLINT_PLAYER_SCENE}" DIRECTORY)
endif()
set(FLINT_PLAYER_PROFILE "2D" CACHE STRING "Player rendering modules")
set_property(CACHE FLINT_PLAYER_PROFILE PROPERTY STRINGS 2D Scene)
option(FLINT_BUILD_EDITOR "Build the desktop editor" ON)
option(BUILD_TESTING "Build tests" ON)
if(BUILD_TESTING)
    enable_testing()
endif()

# Keep runtime files beside obj, while standalone -B builds remain self-contained.
set(flint_output_dir "${CMAKE_BINARY_DIR}")
if(CMAKE_BINARY_DIR STREQUAL "${CMAKE_SOURCE_DIR}/out/build/windows-x64/obj")
    cmake_path(GET CMAKE_BINARY_DIR PARENT_PATH flint_output_dir)
endif()
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER "CMake")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT CLI)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
if(MSVC)
    add_compile_options(/utf-8 /permissive- /sdl)
endif()

function(flint_headers target directory)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS "src/${directory}/*.h" "src/${directory}/*.hpp")
    target_sources(${target} PRIVATE ${headers})
    source_group(TREE "${CMAKE_SOURCE_DIR}/src/${directory}" FILES ${headers})
endfunction()

include(cmake/FlintCore.cmake)

add_library(FlintDomain STATIC
    src/Domain/Scene/SceneData.cpp
    src/Domain/Scene/WorldTransforms.cpp
    src/Domain/Math/Matrix4x4.cpp
    src/Domain/Math/Vector2.cpp
    src/Domain/Math/Vector3.cpp
    src/Domain/Math/Vector4.cpp
    src/Domain/UTF8/UTF8Memory.cpp
)
flint_headers(FlintDomain Domain)
target_link_libraries(FlintDomain PUBLIC FlintCore)

add_library(FlintApplication STATIC src/Application/Editor/SceneSession.cpp src/Application/Editor/ProjectSession.cpp)
target_sources(FlintApplication PRIVATE src/Application/Editor/Actions.cpp src/Application/Editor/Shortcuts.cpp)
flint_headers(FlintApplication Application)
target_link_libraries(FlintApplication PUBLIC FlintDomain PRIVATE FlintSceneIO)

add_library(FlintSceneIO STATIC src/Infrastructure/IO/SceneSerializer.cpp src/Infrastructure/IO/WorldDocument.cpp)
target_link_libraries(FlintSceneIO PUBLIC FlintDomain)

add_library(FlintInfrastructure STATIC
    src/Infrastructure/IO/TextFile.cpp
    src/Infrastructure/IO/ToolAssets.cpp
    src/Infrastructure/IO/Directory.cpp
    src/Infrastructure/IO/ProjectFiles.cpp
)
flint_headers(FlintCore Infrastructure/Allocator)
flint_headers(FlintInfrastructure Infrastructure/IO)
target_compile_definitions(FlintInfrastructure PRIVATE FLINT_ASSETS=L"${CMAKE_SOURCE_DIR}/assets")
target_link_libraries(FlintInfrastructure PUBLIC FlintSceneIO PRIVATE ole32)
set_target_properties(FlintCore FlintDomain FlintApplication FlintSceneIO FlintInfrastructure PROPERTIES FOLDER "Libraries")

add_library(FlintUI STATIC src/Presentation/UI/UI.cpp)
flint_headers(FlintUI Presentation/UI)
target_link_libraries(FlintUI PUBLIC FlintDomain)

set(editor_layout FLINT_LAYOUT=L"${CMAKE_SOURCE_DIR}/assets/editor/Workspace.fview")
add_library(FlintToolCore STATIC
    src/Presentation/CLI/Batch.cpp
    src/Presentation/Shared/SceneReport.cpp
    src/Presentation/Shared/Operations.cpp
    src/Presentation/Editor/ComponentCatalog.cpp
    src/Presentation/Editor/Commands.cpp
    src/Presentation/Editor/LayoutParser.cpp
    src/Presentation/Editor/WorkspaceFile.cpp
    src/Presentation/Editor/Docking.cpp
    src/Presentation/Editor/Menu.cpp
)
target_link_libraries(FlintToolCore PUBLIC FlintUI FlintApplication PRIVATE FlintInfrastructure)

add_library(FlintWorkspace STATIC EXCLUDE_FROM_ALL
    src/Presentation/Editor/Layout.cpp
    src/Presentation/Editor/Panels.cpp
    src/Presentation/Editor/Terminal.cpp
    src/Presentation/Editor/HistoryPanel.cpp
    src/Presentation/Editor/ShortcutPanel.cpp
)
flint_headers(FlintWorkspace Presentation/Editor)
target_include_directories(FlintWorkspace PUBLIC src/Presentation/Editor)
target_link_libraries(FlintWorkspace PUBLIC FlintToolCore PRIVATE FlintInfrastructure)

option(FLINT_SCRIPT_JIT "Enable x64 FlintScript JIT" OFF)
add_library(FlintScript STATIC EXCLUDE_FROM_ALL src/Domain/Script/Assembly.cpp src/Infrastructure/Script/AssemblyLoader.cpp)
target_link_libraries(FlintScript PUBLIC FlintCore)
if(FLINT_SCRIPT_JIT)
    target_sources(FlintScript PRIVATE src/Infrastructure/Script/JIT.cpp)
    target_compile_definitions(FlintScript PUBLIC FLINT_SCRIPT_JIT)
endif()
add_executable(fshader tools/FShader.cpp)
target_link_libraries(fshader PRIVATE FlintCore d3dcompiler)
target_compile_definitions(fshader PRIVATE NOMINMAX)
set(flint_vulkan_sdk "${CMAKE_SOURCE_DIR}/External/Vulkan/1.4.370.0")
target_compile_definitions(fshader PRIVATE FLINT_SHADER_PATH=L"${CMAKE_SOURCE_DIR}/shader" FLINT_SHADER_BIN=L"${flint_vulkan_sdk}/Bin")
set(shader_export_dir "${flint_output_dir}/shaders/$<CONFIG>")
add_custom_target(FlintShaderExport
    COMMAND "${CMAKE_COMMAND}" "-DTOOL=$<TARGET_FILE:fshader>" "-DOUTPUT=${shader_export_dir}"
            -P "${CMAKE_SOURCE_DIR}/cmake/ExportShaders.cmake"
    DEPENDS fshader VERBATIM)
set_target_properties(FlintShaderExport PROPERTIES FOLDER "Tools")
add_library(FlintScriptCompiler STATIC src/Domain/Script/Graph/Graph.cpp src/Application/Script/Compiler.cpp)
target_link_libraries(FlintScriptCompiler PUBLIC FlintScript)
add_executable(fscript src/Presentation/Script/Entry.cpp src/Infrastructure/Script/Native.cpp)
target_link_libraries(fscript PRIVATE FlintScriptCompiler)
include(cmake/FlintNative.cmake)
option(FLINT_SCRIPT_AOT "Compile trusted Player scripts to native code" OFF)
if(FLINT_SCRIPT_AOT AND FLINT_SCRIPT_JIT)
    message(FATAL_ERROR "Choose either AOT or JIT for Player scripts")
endif()

if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR OR FLINT_BUILD_PLAYER)
    if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR OR FLINT_GRAPHICS_API STREQUAL "Vulkan")
        include(cmake/Vulkan.cmake)
    endif()
    add_library(FlintScene2D STATIC src/Presentation/Scene/Scene2D.cpp src/Presentation/Scene/DrawScene2D.cpp)
    target_link_libraries(FlintScene2D PUBLIC FlintDomain)
endif()
if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR OR (FLINT_BUILD_PLAYER AND FLINT_PLAYER_PROFILE STREQUAL "Scene" AND FLINT_GRAPHICS_API STREQUAL "Vulkan"))
    include(cmake/Viewport.cmake)
    include(cmake/ScenePrograms.cmake)
endif()

if(FLINT_BUILD_EDITOR)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Editor)
    add_library(FlintEditorWindow STATIC src/Presentation/Editor/Editor.cpp)
    target_compile_definitions(FlintEditorWindow PUBLIC UNICODE NOMINMAX)
    add_library(FlintEditorRenderer STATIC src/Presentation/Editor/EditorRenderer.cpp)
    target_link_libraries(FlintEditorRenderer PUBLIC FlintUI)
    target_sources(FlintEditorWindow PRIVATE
        src/Presentation/Editor/PackagePanel.cpp
        src/Presentation/Editor/PackageRemoval.cpp
        src/Presentation/Editor/PackageStore.cpp
        src/Presentation/Editor/DirectWriteRasterizer.cpp
        src/Presentation/Editor/Win32Shortcuts.cpp
        src/Presentation/Editor/VulkanRenderer.cpp
        src/Presentation/Editor/VulkanViewport.cpp
    )
    target_link_libraries(FlintEditorWindow PUBLIC FlintWorkspace FlintEditorRenderer
                          PRIVATE FlintRendering user32 dwrite dwmapi comdlg32 advapi32 windowsapp)
    set_target_properties(FlintEditorWindow FlintEditorRenderer PROPERTIES FOLDER "Libraries/Presentation")
    file(GLOB panel_layouts CONFIGURE_DEPENDS assets/editor/Panels/*.fview assets/editor/*.fstyle)
    target_compile_definitions(FlintEditorWindow PRIVATE
        FLINT_CMAKE=L"${CMAKE_COMMAND}" FLINT_ROOT=L"${CMAKE_SOURCE_DIR}")
    add_executable(Editor WIN32 src/Presentation/Editor/Entry.cpp src/Presentation/Editor/ViewPreview.cpp assets/editor/Workspace.fview ${panel_layouts})
    set_target_properties(Editor PROPERTIES OUTPUT_NAME editor)
    target_link_libraries(Editor PRIVATE FlintEditorWindow FlintViewport)
    flint_scene_library(Editor bin)
    install(FILES ${scene_modules} DESTINATION Scenes COMPONENT Editor)
    install(DIRECTORY assets/packages DESTINATION assets COMPONENT Editor)
    install(FILES tools/ReadPackage.ps1 DESTINATION tools COMPONENT Editor)
endif()

add_library(FlintWindow STATIC EXCLUDE_FROM_ALL src/Presentation/Window.cpp src/Presentation/GUI.h)
target_link_libraries(FlintWindow PUBLIC FlintDomain PRIVATE user32)
set_target_properties(FlintUI FlintToolCore FlintWorkspace FlintWindow PROPERTIES FOLDER "Libraries/Presentation")

if(FLINT_BUILD_PLAYER)
    add_executable(Player WIN32 src/Presentation/Player/Entry.cpp)
    target_link_libraries(Player PRIVATE FlintWindow FlintInfrastructure user32)
    if(FLINT_SCRIPT_AOT AND FLINT_PLAYER_PROFILE STREQUAL "Scene")
        if(FLINT_SCENE_SOURCE)
            flint_scene_aot(Player "${FLINT_SCENE_SOURCE}")
        else()
            flint_scene_aot(Player "${project_dir}/Main.fscript")
        endif()
    endif()
    if(NOT FLINT_GRAPHICS_API STREQUAL "Vulkan")
        include(cmake/PlayerShaders.cmake)
        flint_player_shaders(Player "${FLINT_GRAPHICS_API}")
        target_sources(Player PRIVATE src/Presentation/Player/DesktopPlayer.cpp src/Application/Scene/SceneProgram.cpp
            src/Presentation/Scene/SceneView.cpp src/Infrastructure/GL/Renderer2D.cpp src/Infrastructure/GL/Primitives.cpp)
        target_link_libraries(Player PRIVATE FlintScene2D FlintScript)
        if(FLINT_GRAPHICS_API STREQUAL "DirectX")
            target_sources(Player PRIVATE src/Presentation/Player/DirectPlayer.cpp)
            target_link_libraries(Player PRIVATE d3d11)
        elseif(FLINT_GRAPHICS_API STREQUAL "OpenGL")
            target_sources(Player PRIVATE src/Presentation/Player/OpenGLPlayer.cpp)
            target_link_libraries(Player PRIVATE opengl32 gdi32)
        else()
            message(FATAL_ERROR "Unsupported Windows Player API")
        endif()
        if(FLINT_PLAYER_PROFILE STREQUAL "Scene")
            file(GLOB project_script CONFIGURE_DEPENDS "${project_dir}/Main.fscript")
            if(project_script AND NOT FLINT_SCRIPT_AOT)
                set(player_dir "${CMAKE_BINARY_DIR}/player/$<CONFIG>")
                flint_player_assembly("${project_script}" "${player_dir}")
                install(FILES "${player_dir}/Main.fassembly" DESTINATION . COMPONENT Player)
            endif()
        elseif(FLINT_PLAYER_PROFILE STREQUAL "2D")
            target_compile_definitions(Player PRIVATE FLINT_ONLY_2D)
            if(FLINT_SCRIPT AND NOT FLINT_SCRIPT_AOT)
                target_compile_definitions(Player PRIVATE FLINT_PLAYER_ASSEMBLY)
            endif()
        else()
            message(FATAL_ERROR "Invalid Player profile")
        endif()
    elseif(FLINT_PLAYER_PROFILE STREQUAL "2D")
        target_sources(Player PRIVATE src/Presentation/Player/Player2D.cpp)
        target_link_libraries(Player PRIVATE FlintScene2D FlintRendering2D)
    elseif(FLINT_PLAYER_PROFILE STREQUAL "Scene")
        target_sources(Player PRIVATE src/Presentation/Player/PlayerScene.cpp)
        target_link_libraries(Player PRIVATE FlintViewport)
        flint_player_program()
        if(NOT FLINT_SCRIPT_AOT)
            flint_scene_packages()
        endif()
    else()
        message(FATAL_ERROR "FLINT_PLAYER_PROFILE must be 2D or Scene")
    endif()
    target_compile_definitions(Player PRIVATE UNICODE NOMINMAX)
    set_target_properties(Player PROPERTIES OUTPUT_NAME player
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/player/$<CONFIG>")
    add_custom_target(PlayerScene
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/player/$<CONFIG>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FLINT_PLAYER_SCENE}" "${CMAKE_BINARY_DIR}/player/$<CONFIG>/main.flint"
        VERBATIM)
    add_dependencies(Player PlayerScene)
    install(TARGETS Player RUNTIME DESTINATION . COMPONENT Player)
    install(FILES "${FLINT_PLAYER_SCENE}" DESTINATION . RENAME main.flint COMPONENT Player)
endif()

add_executable(CLI src/Presentation/CLI/Entry.cpp)
set_target_properties(CLI PROPERTIES OUTPUT_NAME cli)
target_link_libraries(CLI PRIVATE FlintToolCore shell32)
option(FLINT_COMPACT_TOOLS "Prefer smaller Release binaries for editing and automation" ON)
option(FLINT_FAST_EDITING "Optimize scene and UI operations for speed" OFF)
if(MSVC AND FLINT_COMPACT_TOOLS)
    if(FLINT_FAST_EDITING)
        set_source_files_properties(src/Application/Editor/SceneSession.cpp src/Presentation/Editor/Layout.cpp
            PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Release>:/O2>")
    endif()
    foreach(tool FlintSceneIO FlintApplication FlintToolCore FlintWorkspace FlintUI FlintEditorWindow FlintEditorRenderer CLI Editor)
        if(TARGET ${tool})
            set_property(TARGET ${tool} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
            if(FLINT_FAST_EDITING AND tool STREQUAL "FlintUI")
                continue()
            endif()
            target_compile_options(${tool} PRIVATE "$<$<CONFIG:Release>:/O1;/Gy;/Gw>")
        endif()
    endforeach()
endif()
add_library(MCPProtocol STATIC src/Presentation/MCP/Server.cpp)
target_include_directories(MCPProtocol PUBLIC src)
target_link_libraries(MCPProtocol PRIVATE windowsapp)
add_executable(MCP src/Presentation/MCP/Entry.cpp src/Presentation/MCP/Tools.cpp)
target_link_libraries(MCP PRIVATE MCPProtocol FlintToolCore FlintInfrastructure)
set_target_properties(MCP PROPERTIES OUTPUT_NAME flint-mcp)
set(apps CLI MCP)
if(TARGET Editor)
    list(APPEND apps Editor)
endif()
if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    if(TARGET Editor)
        add_dependencies(Editor CLI)
    endif()
    foreach(app IN LISTS apps)
        target_sources(${app} PRIVATE tools/VisualStudio/debug.natvis)
    endforeach()
endif()
set_target_properties(${apps} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${flint_output_dir}/bin/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
foreach(app IN LISTS apps)
    install(TARGETS ${app} RUNTIME DESTINATION . COMPONENT ${app})
    install(DIRECTORY assets/component DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.component")
    install(DIRECTORY assets/command DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.command")
    install(DIRECTORY assets/editor DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.fview" PATTERN "*.fstyle")
endforeach()
if(TARGET Editor)
    install(DIRECTORY assets/icon DESTINATION assets COMPONENT Editor OPTIONAL
            FILES_MATCHING PATTERN "*.svg" PATTERN "*.png" PATTERN "*.ico")
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
option(FLINT_SCRIPT "Enable FlintScript in 2D Player" OFF)
if(FLINT_SCRIPT AND TARGET Player AND FLINT_PLAYER_PROFILE STREQUAL "2D")
    set(FLINT_SCRIPT_SOURCE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Main.fscript" CACHE FILEPATH "Player script")
    set(assembly "${CMAKE_BINARY_DIR}/player/$<CONFIG>/Main.fassembly")
    add_custom_target(PlayerScript
        BYPRODUCTS "${assembly}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/player/$<CONFIG>"
        COMMAND fscript build "${FLINT_SCRIPT_SOURCE}" "${assembly}"
        DEPENDS fscript "${FLINT_SCRIPT_SOURCE}" VERBATIM)
    set(FLINT_SCRIPT_DEPENDENCIES "" CACHE STRING "Precompiled .fassembly files for Player")
    foreach(module IN LISTS FLINT_SCRIPT_DEPENDENCIES)
        get_filename_component(filename "${module}" NAME)
        string(TOLOWER "${filename}" key)
        if(NOT filename MATCHES "^[A-Za-z_][A-Za-z0-9_]*[.]fassembly$" OR key STREQUAL "main.fassembly" OR key IN_LIST module_keys)
            message(FATAL_ERROR "Invalid or duplicate module: ${filename}")
        endif()
        list(APPEND module_keys "${key}")
        add_custom_command(TARGET PlayerScript POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${module}" "${CMAKE_BINARY_DIR}/player/$<CONFIG>/${filename}"
            VERBATIM)
        if(NOT FLINT_SCRIPT_AOT)
            install(FILES "${module}" DESTINATION . COMPONENT Player)
        endif()
    endforeach()
    add_dependencies(Player PlayerScript)
    target_compile_definitions(Player PRIVATE FLINT_SCRIPT)
    if(FLINT_SCRIPT_AOT)
        flint_native(MainNative "${assembly}" ${FLINT_SCRIPT_DEPENDENCIES})
        add_dependencies(MainNative PlayerScript)
        set_target_properties(MainNative PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/player/$<CONFIG>")
        target_link_libraries(Player PRIVATE MainNative)
        target_compile_definitions(Player PRIVATE FLINT_SCRIPT_AOT)
        install(TARGETS MainNative RUNTIME DESTINATION . COMPONENT Player)
    else()
        target_link_libraries(Player PRIVATE FlintScript)
        install(FILES "${assembly}" DESTINATION . COMPONENT Player)
    endif()
endif()
if(BUILD_TESTING)
    if(EXISTS "${flint_vulkan_sdk}/Bin/spirv-cross.exe")
        add_test(NAME FShaderExport COMMAND ${CMAKE_COMMAND}
            "-DTOOL=$<TARGET_FILE:fshader>" "-DOUTPUT=${CMAKE_BINARY_DIR}/shader-tests/$<CONFIG>/cross targets"
            -P "${CMAKE_SOURCE_DIR}/tests/FShaderExport.cmake")
    endif()
    add_test(NAME FShader COMMAND ${CMAKE_COMMAND}
        "-DTOOL=$<TARGET_FILE:fshader>" "-DOUTPUT=${CMAKE_BINARY_DIR}/shader-tests/$<CONFIG>"
        -P "${CMAKE_SOURCE_DIR}/tests/FShader.cmake")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/script-tests")
    add_test(NAME FlintScriptRoundTrip COMMAND ${CMAKE_COMMAND}
        "-DTOOL=$<TARGET_FILE:fscript>" -P "${CMAKE_SOURCE_DIR}/tests/FlintScript.cmake")
    set_tests_properties(FlintScriptRoundTrip PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/script-tests")
endif()
add_executable(ScriptBench EXCLUDE_FROM_ALL tools/ScriptBench/Bench.cpp)
target_link_libraries(ScriptBench PRIVATE FlintScript)


set(bench_dir "${CMAKE_BINARY_DIR}/$<CONFIG>")
foreach(module IN ITEMS MathLib Bench)
    set(input "${CMAKE_SOURCE_DIR}/tools/ScriptBench/${module}.fscript")
    add_custom_command(OUTPUT "${bench_dir}/${module}.fassembly"
        COMMAND fscript build "${input}" "${bench_dir}/${module}.fassembly"
        DEPENDS fscript "${input}" VERBATIM)
endforeach()
flint_native(BenchNative "${bench_dir}/Bench.fassembly" "${bench_dir}/MathLib.fassembly")
add_dependencies(ScriptBench BenchNative)
if(MSVC)
    target_compile_options(BenchNative PRIVATE /arch:AVX2)
endif()
if(BUILD_TESTING AND FLINT_SCRIPT_JIT)
    add_executable(ScriptJITTests tests/ScriptJIT.cpp)
    target_link_libraries(ScriptJITTests PRIVATE FlintScript)
    set(jit_dir "${CMAKE_BINARY_DIR}/jit-tests/$<CONFIG>")
    add_custom_target(JITFixtures
        COMMAND ${CMAKE_COMMAND} -E make_directory "${jit_dir}"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tools/ScriptBench/MathLib.fscript" "${jit_dir}/MathLib.fassembly"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tools/ScriptBench/Bench.fscript" "${jit_dir}/Bench.fassembly"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tests/ScriptJIT.fscript" "${jit_dir}/ScriptJIT.fassembly"
        DEPENDS fscript VERBATIM)
    add_dependencies(ScriptJITTests JITFixtures)
    add_test(NAME FlintScriptJIT COMMAND ScriptJITTests "${jit_dir}/ScriptJIT.fassembly")
endif()

if(CMAKE_GENERATOR MATCHES "^Visual Studio" AND NOT flint_output_dir STREQUAL CMAKE_BINARY_DIR)
    include(cmake/DeveloperSolution.cmake)
endif()
