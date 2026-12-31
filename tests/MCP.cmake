cmake_minimum_required(VERSION 3.22)
set(root "${CMAKE_CURRENT_BINARY_DIR}/mcp-workspace")
file(MAKE_DIRECTORY "${root}/projects")
file(COPY "${source}/projects/Cube/Cube.flint" DESTINATION "${root}/projects")
file(COPY "${source}/projects/Worlds" DESTINATION "${root}/projects")
string(RANDOM token)
set(copy "projects/編集-${token}.flint")
set(meta [=["_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}]=])
set(requests [=[invalid
{"jsonrpc":"2.0","id":1,"method":"server/discover","params":{@meta@}}
{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{@meta@}}
{"jsonrpc":"2.0","id":3,"method":"ping","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"unknown"}}}
{"jsonrpc":"2.0","id":4,"method":"initialize","params":{"protocolVersion":"2025-11-25","clientInfo":{"name":"test","version":"1"},"capabilities":{}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":5,"method":"tools/list"}
{"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"list_projects"}}
{"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"scene_check","arguments":{"path":"projects/Worlds/Worlds.flint"}}}
{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"scene_edit","arguments":{"path":"projects/Cube.flint","output":"@copy@","edits":["select","cube","position","1","0","5"]}}}
{"jsonrpc":"2.0","id":9,"method":"tools/call","params":{"name":"scene_inspect","arguments":{"path":"@copy@"}}}
{"jsonrpc":"2.0","id":10,"method":"tools/call","params":{"name":"scene_edit","arguments":{"path":"projects/Cube.flint","output":"@copy@","edits":["create"]}}}
{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"scene_check","arguments":{"path":"../outside.flint"}}}
{"jsonrpc":"2.0","id":12,"method":"tools/call","params":{"name":"scene_check","arguments":{}}}
{"jsonrpc":"2.0","id":13,"method":"tools/call","params":{"name":"version","arguments":{"extra":true}}}
{"jsonrpc":"2.0","id":14,"method":"tools/call","params":{"name":"scene_edit","arguments":{"path":"a.flint","output":"b.flint","edits":[1]}}}
{"jsonrpc":"2.0","id":15,"method":"tools/call","params":{"name":"commands"}}
{"jsonrpc":"2.0","id":16,"method":"tools/call","params":{"name":"version"}}
{"jsonrpc":"2.0","id":17,"method":"tools/call","params":{"name":"ui_check"}}
{"jsonrpc":"2.0","id":18,"method":"tools/call","params":{"name":"ui_tree"}}
{"jsonrpc":"2.0","id":"last","method":"unknown"}
{"jsonrpc":2,"id":20,"method":"ping"}
{"jsonrpc":"2.0","id":21,"method":"ping","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":1}}}
{"jsonrpc":"2.0","id":1.5,"method":"ping"}
{"jsonrpc":"2.0","id":9007199254740993,"method":"ping","params":{"nested":{"id":0}}}
{"jsonrpc":"2.0","id":"雪⛄","method":"ping"}
]=])
string(CONFIGURE "${requests}" requests @ONLY)
file(WRITE "${root}/input.jsonl" "${requests}")
execute_process(COMMAND "${server}" "${root}" INPUT_FILE "${root}/input.jsonl"
    OUTPUT_FILE "${root}/output.jsonl" COMMAND_ERROR_IS_FATAL ANY)
file(STRINGS "${root}/output.jsonl" replies ENCODING UTF-8)
list(LENGTH replies count)
if(NOT count EQUAL 25)
    message(FATAL_ERROR "Unexpected response count: ${count}")
endif()
function(check index pattern)
    list(GET replies ${index} reply)
    string(JSON value GET "${reply}" ${ARGN})
    if(NOT value MATCHES "${pattern}")
        message(FATAL_ERROR "Reply ${index}: ${reply}")
    endif()
endfunction()
check(0 -32700 error code)
check(1 2026-07-28 result supportedVersions 0)
check(2 complete result resultType)
check(3 -32022 error code)
check(4 2025-11-25 result protocolVersion)
check(5 scene_edit result tools)
check(6 Cube.flint result content 0 text)
check(7 objects result content 0 text)
check(8 objects result content 0 text)
check(9 [=["position":\[1,0,5\]]=] result content 0 text)
foreach(i RANGE 10 14)
    check(${i} ON result isError)
endforeach()
check(15 select result content 0 text)
check(16 FlintEngine result content 0 text)
check(17 OK result content 0 text)
check(18 inspector result content 0 text)
check(19 last id)
check(19 -32601 error code)
check(20 -32600 error code)
check(21 -32022 error code)
check(22 -32600 error code)
check(23 "^9007199254740993$" id)
check(24 "^雪⛄$" id)
file(REMOVE "${root}/${copy}")
