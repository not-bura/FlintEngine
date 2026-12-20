file(MAKE_DIRECTORY "${stage}/Scenes")
file(COPY_FILE "${player}" "${stage}/player.exe" ONLY_IF_DIFFERENT)
execute_process(COMMAND "${compiler}" build "${project}/Game.fscript" "${stage}/Scenes/Cube.fassembly"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${stage}/player.exe" --smoke "${project}/Cube.flint" COMMAND_ERROR_IS_FATAL ANY)
