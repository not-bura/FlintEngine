string(RANDOM LENGTH 12 suffix)
set(dir "${CMAKE_CURRENT_BINARY_DIR}/parity-${suffix}")
file(MAKE_DIRECTORY "${dir}")
foreach(app cli editor)
    set(output "${dir}/${app}.flint")
    execute_process(COMMAND "${${app}}" scene edit "${input}" "${output}"
        reset create create-child duplicate delete undo redo
        RESULT_VARIABLE status OUTPUT_VARIABLE report ERROR_VARIABLE diagnostic)
    if(NOT status STREQUAL "0" OR NOT report MATCHES "objects\":6")
        message(FATAL_ERROR "${app} edit failed: ${status} ${report} ${diagnostic}")
    endif()
    set(extended "${dir}/${app}-extended.flint")
    execute_process(COMMAND "${${app}}" scene edit "${input}" "${extended}"
        select cube position 4 0 0 add-component "Player Tag" create-child position 0 2 3 set-property Transform positionX 1 undo redo
        add-component Health set-property Health points 77 set-property Health invincible 1
        remove-component Health undo redo undo
        add-component Rectangle add-component Circle remove-component Rectangle undo
        RESULT_VARIABLE status ERROR_VARIABLE diagnostic)
    if(NOT status STREQUAL "0")
        message(FATAL_ERROR "Entity edit failed: ${diagnostic}")
    endif()
    execute_process(COMMAND "${${app}}" scene inspect "${extended}" OUTPUT_VARIABLE json RESULT_VARIABLE status)
    string(JSON key GET "${json}" properties Transform 0 key)
    string(JSON y GET "${json}" entities 3 position 1)
    if(NOT key STREQUAL "positionX" OR NOT y EQUAL 2)
        message(FATAL_ERROR "Property schema or axis update failed")
    endif()
    string(JSON parent GET "${json}" entities 3 parent)
    string(JSON x GET "${json}" entities 3 worldMatrix 12)
    string(JSON type GET "${json}" entities 3 components 3)
    string(JSON points GET "${json}" entities 3 values 0 value)
    string(JSON flag GET "${json}" entities 3 values 2 value)
    string(JSON max GET "${json}" properties Health 0 max)
    if(NOT points EQUAL 77 OR NOT flag EQUAL 1 OR NOT max EQUAL 1000)
        message(FATAL_ERROR "Component values or metadata lost")
    endif()
    string(JSON tag GET "${json}" entities 2 components 2)
    if(NOT status STREQUAL "0" OR NOT parent STREQUAL "cube" OR NOT x EQUAL 6 OR NOT type STREQUAL "Circle"
       OR NOT tag STREQUAL "Player Tag")
        message(FATAL_ERROR "Unexpected scene report: ${json}")
    endif()
    file(SHA256 "${extended}" ${app}_extended_hash)
    foreach(bad "select;missing" "add-component;Cube" "position;1;nan;2" "scale;1;2"
                "set-property;Transform;scaleW;1" "set-property;Cube;positionX;1" "set-property;Transform;scaleX;inf"
                "add-component;Health;set-property;Health;points;1.5"
                "add-component;Health;set-property;Health;points;1001"
                "add-component;Health;set-property;Health;invincible;2"
                "set-property;Health;points;1")
        execute_process(COMMAND "${${app}}" scene edit "${input}" "${extended}.bad" select cube ${bad}
            RESULT_VARIABLE status)
        if(status STREQUAL "0" OR EXISTS "${extended}.bad")
            message(FATAL_ERROR "Invalid edit was saved: ${bad}")
        endif()
    endforeach()
    file(SHA256 "${output}" ${app}_hash)
    execute_process(COMMAND "${${app}}" scene edit "${input}" "${output}" delete RESULT_VARIABLE status)
    file(SHA256 "${output}" current)
    if(NOT status STREQUAL "1" OR NOT current STREQUAL ${app}_hash)
        message(FATAL_ERROR "${app} failed overwrite protection")
    endif()
    execute_process(COMMAND "${${app}}" scene edit "${input}" "${output}.bad" create exit RESULT_VARIABLE status)
    if(NOT status STREQUAL "2" OR EXISTS "${output}.bad")
        message(FATAL_ERROR "${app} wrote a partial edit")
    endif()
endforeach()
if(NOT cli_hash STREQUAL editor_hash OR NOT cli_extended_hash STREQUAL editor_extended_hash)
    message(FATAL_ERROR "Scene snapshots differ")
endif()
file(REMOVE "${dir}/cli.flint" "${dir}/editor.flint")
file(REMOVE_RECURSE "${dir}")
