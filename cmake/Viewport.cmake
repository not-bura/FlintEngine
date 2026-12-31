add_library(FlintViewport STATIC
    src/Application/Scene/SceneProgram.cpp
    src/Presentation/Scene/SceneView.cpp
    src/Presentation/Scene/SceneViewport.cpp
    src/Presentation/Scene/ViewportInput.cpp
    src/Presentation/Scene/GraphicsControls.cpp
    src/Presentation/Scene/MeshPass.cpp
    src/Presentation/Scene/Cursor.cpp
    src/Presentation/Scene/SurfacePass.cpp
    src/Presentation/Scene/TerrainPass.cpp
    src/Presentation/Scene/TraceControls.cpp
    src/Presentation/Scene/TraceSettings.cpp
)
flint_headers(FlintViewport Presentation/Scene)
target_link_libraries(FlintViewport PUBLIC FlintScene2D FlintRendering FlintScript PRIVATE FlintInfrastructure user32)
target_compile_definitions(FlintViewport PRIVATE NOMINMAX UNICODE)
set_target_properties(FlintViewport PROPERTIES FOLDER "Libraries/Presentation")

add_dependencies(FlintViewport FlintShaders)
