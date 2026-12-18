add_library(FlintSampleRuntime STATIC
    src/Samples/CornellSample.cpp
    src/Samples/MeshSamples.cpp
    src/Samples/SampleRuntime.cpp
    src/Samples/SampleControls.cpp
    src/Samples/Shapes2D.cpp
    src/Samples/StudioSample.cpp
    src/Samples/TerrainDemo.cpp
)
flint_headers(FlintSampleRuntime Samples)
add_dependencies(FlintSampleRuntime FlintShaders)
target_link_libraries(FlintSampleRuntime PUBLIC FlintRendering FlintApplication PRIVATE user32)
set_target_properties(FlintSampleRuntime PROPERTIES FOLDER "Libraries/Presentation")

if(FLINT_BUILD_SAMPLES)
    add_executable(Samples WIN32 src/Presentation/Entry.cpp src/Samples/SampleApplication.cpp)
    target_link_libraries(Samples PRIVATE FlintSampleRuntime FlintWindow FlintInfrastructure shell32)
    set_target_properties(Samples PROPERTIES
        FOLDER "Samples"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/samples/$<CONFIG>"
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
endif()
