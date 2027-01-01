function(flint_player_assembly script destination)
    add_custom_target(PlayerProgram
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}"
        COMMAND fscript build "${script}" "${destination}/Main.fassembly"
        DEPENDS fscript "${script}" VERBATIM)
    add_dependencies(Player PlayerProgram)
    target_compile_definitions(Player PRIVATE FLINT_PLAYER_ASSEMBLY)
endfunction()

function(flint_scene_aot target script)
    if(NOT EXISTS "${script}")
        message(FATAL_ERROR "Scene AOT requires Main.fscript next to the project")
    endif()
    # Refresh the input even when switching to an older project in the same build tree.
    set(input "${CMAKE_CURRENT_BINARY_DIR}/native/${target}/Project.fscript")
    configure_file("${script}" "${input}" COPYONLY)
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/native/${target}/$<CONFIG>")
    set(source "${folder}/SceneNative.cpp")
    add_custom_command(OUTPUT "${source}"
        BYPRODUCTS "${folder}/SceneNative.fassembly"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${folder}"
        COMMAND fscript build "${input}" "${folder}/SceneNative.fassembly"
        COMMAND fscript scene-native "${folder}/SceneNative.fassembly" "${source}"
        DEPENDS fscript "${input}" VERBATIM)
    target_sources(${target} PRIVATE "${source}")
    target_compile_definitions(${target} PRIVATE FLINT_SCENE_AOT)
endfunction()

function(flint_native target assembly)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/native/$<CONFIG>/${target}.cpp")
    add_custom_command(OUTPUT "${source}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/native/$<CONFIG>"
        COMMAND fscript native "${assembly}" "${source}"
        DEPENDS fscript "${assembly}" ${ARGN}
        VERBATIM)
    add_library(${target} SHARED EXCLUDE_FROM_ALL "${source}")
    if(MSVC)
        target_compile_options(${target} PRIVATE /fp:precise "$<$<CONFIG:Release>:/Ob3>")
    endif()
endfunction()
