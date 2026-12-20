cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use Windows x64 for this target. For Android use android/CMakeLists.txt via Gradle.")
endif()

option(FLINT_BUILD_SAMPLES "Build the standalone Vulkan sample application" OFF)
option(FLINT_BUILD_PLAYER "Build a standalone player" OFF)
set(FLINT_PLAYER_PROFILE "2D" CACHE STRING "Player rendering modules")
set_property(CACHE FLINT_PLAYER_PROFILE PROPERTY STRINGS 2D Scene)
option(FLINT_BUILD_EDITOR "Build the desktop editor" ON)
include(CTest)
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

add_library(FlintDomain STATIC
    src/Domain/Collections/Query.cpp
    src/Domain/Math/Matrix4x4.cpp
    src/Domain/Math/Vector2.cpp
    src/Domain/Math/Vector3.cpp
    src/Domain/Math/Vector4.cpp
    src/Domain/UTF16/UTF16.cpp
    src/Domain/UTF8/UTF8Char.cpp
    src/Domain/UTF8/UTF8Memory.cpp
    src/Domain/UTF8/UTF8String.cpp
    src/Domain/UTF8/UTF8Text.cpp
    src/Domain/IO/Path.cpp
    src/Domain/UTF8/UTF8StringBuilder.cpp
)
flint_headers(FlintDomain Domain)
target_include_directories(FlintDomain PUBLIC src)

add_library(FlintRuntime STATIC src/Runtime/SceneData.cpp src/Runtime/WorldTransforms.cpp)
target_link_libraries(FlintRuntime PUBLIC FlintDomain)
add_library(FlintApplication STATIC src/Application/Editor/SceneSession.cpp src/Application/Editor/ProjectSession.cpp)
target_sources(FlintApplication PRIVATE src/Application/Editor/Actions.cpp src/Application/Editor/Shortcuts.cpp)
flint_headers(FlintApplication Application)
target_link_libraries(FlintApplication PUBLIC FlintRuntime)

add_library(FlintInfrastructure STATIC
    src/Infrastructure/Allocator/OSAllocator.cpp
    src/Infrastructure/IO/Timer.cpp
    src/Infrastructure/IO/TextFile.cpp
    src/Infrastructure/IO/ToolAssets.cpp
    src/Infrastructure/IO/Directory.cpp
    src/Infrastructure/IO/ProjectFiles.cpp
    src/Infrastructure/VM/Stack.cpp
    src/Infrastructure/VM/VM.cpp
    src/Infrastructure/VM/VMCompiler.cpp
)
foreach(directory IN ITEMS Allocator IO VM)
    flint_headers(FlintInfrastructure Infrastructure/${directory})
endforeach()
target_compile_definitions(FlintInfrastructure PRIVATE FLINT_ASSETS=L"${CMAKE_SOURCE_DIR}/assets")
target_link_libraries(FlintInfrastructure PUBLIC FlintDomain)
set_target_properties(FlintDomain FlintApplication FlintInfrastructure PROPERTIES FOLDER "Libraries")

add_library(FlintUI STATIC src/Presentation/UI/UI.cpp)
flint_headers(FlintUI Presentation/UI)
target_link_libraries(FlintUI PUBLIC FlintDomain)

set(editor_layout FLINT_LAYOUT=L"${CMAKE_SOURCE_DIR}/assets/editor/Workspace.ui")
add_library(FlintToolCore STATIC
    src/Presentation/CLI/Batch.cpp
    src/Presentation/CLI/SceneReport.cpp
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
add_library(FlintScript STATIC EXCLUDE_FROM_ALL src/Script/Assembly.cpp)
target_include_directories(FlintScript PUBLIC src)
if(FLINT_SCRIPT_JIT)
    target_sources(FlintScript PRIVATE src/Script/Jit.cpp)
    target_compile_definitions(FlintScript PUBLIC FLINT_SCRIPT_JIT)
endif()
add_executable(fscript src/Script/Graph.cpp src/Script/Compiler.cpp src/Script/Native.cpp)
target_link_libraries(fscript PRIVATE FlintScript)
include(cmake/FlintNative.cmake)
option(FLINT_SCRIPT_AOT "Compile trusted 2D scripts to a native DLL" OFF)

if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR OR FLINT_BUILD_PLAYER)
    include(cmake/Vulkan.cmake)
    add_library(FlintScene2D STATIC src/Runtime/Scene2D.cpp src/Runtime/DrawScene2D.cpp)
    target_link_libraries(FlintScene2D PUBLIC FlintRuntime)
endif()
if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR OR (FLINT_BUILD_PLAYER AND FLINT_PLAYER_PROFILE STREQUAL "Scene"))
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
        src/Presentation/Editor/DirectWriteRasterizer.cpp
        src/Presentation/Editor/Win32Shortcuts.cpp
        src/Presentation/Editor/VulkanRenderer.cpp
        src/Presentation/Editor/VulkanViewport.cpp
    )
    target_link_libraries(FlintEditorWindow PUBLIC FlintWorkspace FlintEditorRenderer
                          PRIVATE FlintRendering user32 dwrite dwmapi comdlg32 advapi32)
    set_target_properties(FlintEditorWindow FlintEditorRenderer PROPERTIES FOLDER "Libraries/Presentation")
    file(GLOB panel_layouts CONFIGURE_DEPENDS assets/editor/Panels/*.ui)
    target_compile_definitions(FlintEditorWindow PRIVATE
        FLINT_CMAKE=L"${CMAKE_COMMAND}" FLINT_ROOT=L"${CMAKE_SOURCE_DIR}")
    add_executable(Editor WIN32 src/Presentation/Editor/Entry.cpp assets/editor/Workspace.ui ${panel_layouts})
    set_target_properties(Editor PROPERTIES OUTPUT_NAME editor)
    target_link_libraries(Editor PRIVATE FlintEditorWindow FlintViewport)
    flint_scene_library(Editor bin)
    install(FILES ${scene_modules} DESTINATION Scenes COMPONENT Editor)
endif()

add_library(FlintWindow STATIC EXCLUDE_FROM_ALL src/Presentation/Window.cpp src/Presentation/GUI.h)
target_link_libraries(FlintWindow PUBLIC FlintDomain PRIVATE user32)
set_target_properties(FlintUI FlintToolCore FlintWorkspace FlintWindow PROPERTIES FOLDER "Libraries/Presentation")

if(FLINT_BUILD_PLAYER)
    set(FLINT_PLAYER_SCENE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Shapes2D.flint" CACHE FILEPATH "Player startup scene")
    add_executable(Player WIN32 src/Presentation/Player/Entry.cpp)
    target_link_libraries(Player PRIVATE FlintWindow FlintInfrastructure user32)
    if(FLINT_PLAYER_PROFILE STREQUAL "2D")
        target_sources(Player PRIVATE src/Presentation/Player/Player2D.cpp)
        target_link_libraries(Player PRIVATE FlintScene2D FlintRendering2D)
    elseif(FLINT_PLAYER_PROFILE STREQUAL "Scene")
        target_sources(Player PRIVATE src/Presentation/Player/PlayerScene.cpp)
        target_link_libraries(Player PRIVATE FlintViewport)
        flint_player_program()
        flint_scene_packages()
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
    foreach(tool FlintRuntime FlintApplication FlintToolCore FlintWorkspace FlintUI FlintEditorWindow FlintEditorRenderer CLI Editor)
        if(TARGET ${tool})
            set_property(TARGET ${tool} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
            if(FLINT_FAST_EDITING AND tool STREQUAL "FlintUI")
                continue()
            endif()
            target_compile_options(${tool} PRIVATE "$<$<CONFIG:Release>:/O1;/Gy;/Gw>")
        endif()
    endforeach()
endif()
set(apps CLI)
if(TARGET Editor)
    list(APPEND apps Editor)
endif()
if(CMAKE_GENERATOR MATCHES "^Visual Studio")
    foreach(app IN LISTS apps)
        target_sources(${app} PRIVATE tools/VisualStudio/debug.natvis)
    endforeach()
endif()
set_target_properties(${apps} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
foreach(app IN LISTS apps)
    install(TARGETS ${app} RUNTIME DESTINATION . COMPONENT ${app})
    install(DIRECTORY assets/component DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.component")
    install(DIRECTORY assets/command DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.command")
    install(DIRECTORY assets/editor DESTINATION assets COMPONENT ${app} FILES_MATCHING PATTERN "*.ui")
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
    set(FLINT_SCRIPT_SOURCE "${CMAKE_SOURCE_DIR}/projects/Shapes2D/Game.fscript" CACHE FILEPATH "Player script")
    set(assembly "${CMAKE_BINARY_DIR}/player/$<CONFIG>/Game.fassembly")
    add_custom_target(PlayerScript
        BYPRODUCTS "${assembly}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/player/$<CONFIG>"
        COMMAND fscript build "${FLINT_SCRIPT_SOURCE}" "${assembly}"
        DEPENDS fscript "${FLINT_SCRIPT_SOURCE}" VERBATIM)
    set(FLINT_SCRIPT_DEPENDENCIES "" CACHE STRING "Precompiled .fassembly files for Player")
    foreach(module IN LISTS FLINT_SCRIPT_DEPENDENCIES)
        get_filename_component(filename "${module}" NAME)
        string(TOLOWER "${filename}" key)
        if(NOT filename MATCHES "^[A-Za-z_][A-Za-z0-9_]*[.]fassembly$" OR key STREQUAL "game.fassembly" OR key IN_LIST module_keys)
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
        flint_native(GameNative "${assembly}" ${FLINT_SCRIPT_DEPENDENCIES})
        add_dependencies(GameNative PlayerScript)
        set_target_properties(GameNative PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/player/$<CONFIG>")
        target_link_libraries(Player PRIVATE GameNative)
        target_compile_definitions(Player PRIVATE FLINT_SCRIPT_AOT)
        install(TARGETS GameNative RUNTIME DESTINATION . COMPONENT Player)
    else()
        target_link_libraries(Player PRIVATE FlintScript)
        install(FILES "${assembly}" DESTINATION . COMPONENT Player)
    endif()
endif()
if(BUILD_TESTING)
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
    add_executable(ScriptJitTests tests/ScriptJit.cpp)
    target_link_libraries(ScriptJitTests PRIVATE FlintScript)
    set(jit_dir "${CMAKE_BINARY_DIR}/jit-tests/$<CONFIG>")
    add_custom_target(JitFixtures
        COMMAND ${CMAKE_COMMAND} -E make_directory "${jit_dir}"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tools/ScriptBench/MathLib.fscript" "${jit_dir}/MathLib.fassembly"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tools/ScriptBench/Bench.fscript" "${jit_dir}/Bench.fassembly"
        COMMAND fscript build "${CMAKE_SOURCE_DIR}/tests/ScriptJit.fscript" "${jit_dir}/ScriptJit.fassembly"
        DEPENDS fscript VERBATIM)
    add_dependencies(ScriptJitTests JitFixtures)
    add_test(NAME FlintScriptJit COMMAND ScriptJitTests "${jit_dir}/ScriptJit.fassembly")
endif()
