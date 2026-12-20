foreach(target IN ITEMS directx opengl metal)
    foreach(name IN ITEMS flat mesh)
        execute_process(COMMAND "${TOOL}" ${target} "${CMAKE_CURRENT_LIST_DIR}/../shader/${name}.fshader"
                        "${OUTPUT}/${target}" COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
endforeach()
