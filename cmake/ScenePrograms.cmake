function(flint_scene_kernel folder module destination)
    set(kernel "${folder}/Trace.comp")
    add_custom_command(OUTPUT "${destination}/${module}.spv"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${destination}"
        COMMAND "${vulkan}/Bin/glslc.exe" -O "${kernel}" -o "${destination}/${module}.spv"
        DEPENDS "${kernel}" "${vulkan}/Bin/glslc.exe" VERBATIM)
endfunction()

# Compile once per project and configuration. Only tooling needs the entire library.
set(scene_dir "${CMAKE_BINARY_DIR}/scene-modules/$<CONFIG>")
file(GLOB scene_inputs CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/projects/*/Trace.comp" "${CMAKE_SOURCE_DIR}/projects/*/*.flint")
file(GLOB scene_sources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/projects/*/Game.fscript")
foreach(source IN LISTS scene_sources)
    get_filename_component(folder "${source}" DIRECTORY)
    get_filename_component(module "${folder}" NAME)
    set(output "${scene_dir}/${module}.fassembly")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${scene_dir}"
        COMMAND fscript build "${source}" "${output}"
        DEPENDS fscript "${source}" VERBATIM)
    list(APPEND scene_modules "${output}")
    if(EXISTS "${folder}/Trace.comp")
        flint_scene_kernel("${folder}" "${module}" "${scene_dir}")
        list(APPEND scene_modules "${scene_dir}/${module}.spv")
    endif()
    if(EXISTS "${folder}/${module}.flint")
        list(APPEND scene_files "${folder}/${module}.flint")
    endif()
endforeach()
add_custom_target(ScenePrograms DEPENDS ${scene_modules})

function(flint_scene_library target directory)
    set(destination "${CMAKE_BINARY_DIR}/${directory}/$<CONFIG>/Scenes")
    if(directory STREQUAL "bin")
        set(destination "${flint_output_dir}/bin/$<CONFIG>/Scenes")
    endif()
    if(NOT TARGET ${directory}Programs)
        add_custom_target(${directory}Programs
            COMMAND ${CMAKE_COMMAND} -E make_directory "${destination}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${scene_modules} "${destination}"
            DEPENDS ScenePrograms VERBATIM)
    endif()
    add_dependencies(${target} ${directory}Programs)
endfunction()

function(flint_player_program)
    get_filename_component(folder "${FLINT_PLAYER_SCENE}" DIRECTORY)
    get_filename_component(module "${folder}" NAME)
    # The scene's Script component identifies the module even when its directory was renamed.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FLINT_PLAYER_SCENE}")
    file(READ "${FLINT_PLAYER_SCENE}" project_data)
    if(project_data MATCHES "\"Script ([a-zA-Z0-9_]+)\"")
        set(module "${CMAKE_MATCH_1}")
    endif()
    set(destination "${CMAKE_BINARY_DIR}/player/$<CONFIG>/Scenes")
    set(output "${destination}/${module}.fassembly")
    if(EXISTS "${folder}/Game.fscript")
        if(EXISTS "${folder}/Trace.comp")
            flint_scene_kernel("${folder}" "${module}" "${destination}")
            set(kernel "${destination}/${module}.spv")
            install(FILES "${kernel}" DESTINATION Scenes COMPONENT Player)
        endif()
        if(FLINT_SCRIPT_AOT)
            if(kernel)
                add_custom_target(PlayerKernel DEPENDS "${kernel}")
                add_dependencies(Player PlayerKernel)
            endif()
            return()
        endif()
        add_custom_command(OUTPUT "${output}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${destination}"
            COMMAND fscript build "${folder}/Game.fscript" "${output}"
            DEPENDS fscript "${folder}/Game.fscript" VERBATIM)
        add_custom_target(PlayerProgram DEPENDS "${output}" ${kernel})
        add_dependencies(Player PlayerProgram)
        install(FILES "${output}" DESTINATION Scenes COMPONENT Player)
    endif()
endfunction()

if(FLINT_BUILD_SAMPLES)
    add_executable(Samples WIN32 src/Presentation/Entry.cpp src/Presentation/Samples/SampleApplication.cpp)
    target_link_libraries(Samples PRIVATE FlintViewport FlintWindow FlintInfrastructure shell32)
    set_target_properties(Samples PROPERTIES FOLDER "Samples"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/samples/$<CONFIG>")
    flint_scene_library(Samples samples)
    add_custom_command(TARGET samplesPrograms POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${scene_files} "${CMAKE_BINARY_DIR}/samples/$<CONFIG>/Scenes"
        VERBATIM)
endif()

function(flint_scene_packages)
    add_custom_target(ScenePackages DEPENDS Player ScenePrograms)
    foreach(file IN LISTS scene_files)
        get_filename_component(name "${file}" NAME_WE)
        set(destination "${CMAKE_BINARY_DIR}/packages/$<CONFIG>/${name}")
        add_custom_command(TARGET ScenePackages POST_BUILD
            COMMAND fscript pack "${scene_dir}/${name}.fassembly" "${destination}/Scenes"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:Player>" "${destination}/player.exe"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${file}" "${destination}/main.flint"
            VERBATIM)
        if("${scene_dir}/${name}.spv" IN_LIST scene_modules)
            add_custom_command(TARGET ScenePackages POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${scene_dir}/${name}.spv" "${destination}/Scenes"
                VERBATIM)
        endif()
    endforeach()
endfunction()
