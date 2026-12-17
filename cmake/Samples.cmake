add_executable(Samples WIN32
    src/Presentation/Entry.cpp
    src/Samples/CornellSample.cpp
    src/Samples/MeshSamples.cpp
    src/Samples/SampleApplication.cpp
    src/Samples/SampleControls.cpp
    src/Samples/Shapes2D.cpp
    src/Samples/StudioSample.cpp
    src/Samples/TerrainDemo.cpp
)
flint_headers(Samples Samples)
add_dependencies(Samples FlintShaders)
target_link_libraries(Samples PRIVATE FlintRendering FlintWindow FlintInfrastructure)
set_target_properties(Samples PROPERTIES
    FOLDER "Samples"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/samples/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
