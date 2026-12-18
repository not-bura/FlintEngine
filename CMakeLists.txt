cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use Windows x64 for this target. For Android use android/CMakeLists.txt via Gradle.")
endif()

option(FLINT_BUILD_SAMPLES "Build the standalone Vulkan sample application" OFF)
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

add_library(FlintApplication STATIC src/Application/Editor/SceneSession.cpp src/Application/Editor/ProjectSession.cpp)
target_sources(FlintApplication PRIVATE src/Application/Editor/Shortcuts.cpp)
flint_headers(FlintApplication Application)
target_link_libraries(FlintApplication PUBLIC FlintDomain)

add_library(FlintInfrastructure STATIC
    src/Infrastructure/Allocator/OSAllocator.cpp
    src/Infrastructure/IO/Timer.cpp
    src/Infrastructure/IO/TextFile.cpp
    src/Infrastructure/IO/Directory.cpp
    src/Infrastructure/IO/ProjectFiles.cpp
    src/Infrastructure/VM/Stack.cpp
    src/Infrastructure/VM/VM.cpp
    src/Infrastructure/VM/VMCompiler.cpp
)
foreach(directory IN ITEMS Allocator IO VM)
    flint_headers(FlintInfrastructure Infrastructure/${directory})
endforeach()
target_link_libraries(FlintInfrastructure PUBLIC FlintDomain)
set_target_properties(FlintDomain FlintApplication FlintInfrastructure PROPERTIES FOLDER "Libraries")

add_library(FlintUI STATIC src/Presentation/UI/UI.cpp)
flint_headers(FlintUI Presentation/UI)
target_link_libraries(FlintUI PUBLIC FlintDomain)

set(editor_layout FLINT_LAYOUT=L"${CMAKE_SOURCE_DIR}/assets/Editor/Workspace.ui")
add_library(FlintWorkspace STATIC
    src/Presentation/Editor/Layout.cpp
    src/Presentation/Editor/Panels.cpp
    src/Presentation/Editor/Terminal.cpp
    src/Presentation/Editor/HistoryPanel.cpp
    src/Presentation/Editor/ShortcutPanel.cpp
    src/Presentation/Editor/Docking.cpp
    src/Presentation/Editor/Menu.cpp
    src/Presentation/Editor/WorkspaceFile.cpp
)
flint_headers(FlintWorkspace Presentation/Editor)
target_include_directories(FlintWorkspace PUBLIC src/Presentation/Editor)
target_compile_definitions(FlintWorkspace PRIVATE ${editor_layout})
target_link_libraries(FlintWorkspace PUBLIC FlintUI FlintApplication PRIVATE FlintInfrastructure)

if(FLINT_BUILD_SAMPLES OR FLINT_BUILD_EDITOR)
    include(cmake/Vulkan.cmake)
    include(cmake/Samples.cmake)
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
                          PRIVATE FlintSampleRuntime FlintRendering user32 dwrite dwmapi comdlg32 advapi32)
    set_target_properties(FlintEditorWindow FlintEditorRenderer PROPERTIES FOLDER "Libraries/Presentation")
    file(GLOB panel_layouts CONFIGURE_DEPENDS assets/Editor/Panels/*.ui)
    add_executable(Editor WIN32 src/Presentation/Editor/Entry.cpp assets/Editor/Workspace.ui ${panel_layouts})
    target_link_libraries(Editor PRIVATE FlintEditorWindow)
endif()

add_library(FlintWindow STATIC src/Presentation/Window.cpp src/Presentation/GUI.h)
target_link_libraries(FlintWindow PUBLIC FlintDomain PRIVATE user32)
set_target_properties(FlintUI FlintWorkspace FlintWindow PROPERTIES FOLDER "Libraries/Presentation")

add_executable(CLI src/Presentation/CLI/Entry.cpp)
target_link_libraries(CLI PRIVATE FlintWorkspace)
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
install(TARGETS ${apps} RUNTIME DESTINATION .)
install(DIRECTORY assets/Editor DESTINATION assets FILES_MATCHING PATTERN "*.ui")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
