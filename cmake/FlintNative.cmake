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
