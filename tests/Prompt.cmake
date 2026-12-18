set(input "${CMAKE_CURRENT_BINARY_DIR}/prompt.txt")
file(WRITE "${input}" "help\nunknown\nui check\nscene check \"${scene}\"\nexit\nui tree\n")
execute_process(COMMAND "${cli}" --interactive INPUT_FILE "${input}" OUTPUT_VARIABLE output
    ERROR_VARIABLE errors RESULT_VARIABLE result TIMEOUT 10)
if(NOT result STREQUAL "0" OR NOT output MATCHES "ui check" OR NOT output MATCHES "OK:"
   OR NOT output MATCHES "objects\":4" OR output MATCHES "panel#inspector" OR NOT errors MATCHES "Usage|usage")
    message(FATAL_ERROR "Prompt failed: ${output} ${errors}")
endif()
execute_process(COMMAND "${cli}" INPUT_FILE "${input}" OUTPUT_VARIABLE output RESULT_VARIABLE result TIMEOUT 10)
if(NOT result STREQUAL "0" OR output MATCHES "flint>" OR NOT output MATCHES "ui check")
    message(FATAL_ERROR "Unexpected prompt on redirected input")
endif()
