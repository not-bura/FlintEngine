function(check expected)
    execute_process(COMMAND "${TOOL}" ${ARGN} RESULT_VARIABLE status OUTPUT_VARIABLE value
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(expected STREQUAL "fail")
        if(NOT status STREQUAL "1")
            message(FATAL_ERROR "Expected rejection: ${ARGN}")
        endif()
    elseif(NOT status STREQUAL "0" OR NOT value STREQUAL expected)
        message(FATAL_ERROR "Unexpected result ${status}: ${value} for ${ARGN}")
    endif()
endfunction()

file(WRITE test.fscript "export fn A(x) { return -(x + 2) * 3 / 2; }\nexport fn B(t) { return cos(t) + 2 * 3; }")
check("" build test.fscript test.fassembly)
file(WRITE test.fscript "export fn A(x) { return unknown; }")
check(fail build test.fscript test.fassembly)
file(REMOVE test.fscript)
check("-6" run test.fassembly A 2)
check("7" run test.fassembly B 0)
check(fail run test.fassembly Missing 0)
file(READ test.fassembly truncated LIMIT 9)
file(WRITE broken.fassembly "${truncated}")
check(fail run broken.fassembly A 2)
file(WRITE broken.fassembly "FASM2")
check(fail run broken.fassembly A 2)
file(APPEND test.fassembly "garbage")
check(fail run test.fassembly A 2)

file(WRITE Ops.fscript "export fn Twice(n) { return n * 2; }")
file(WRITE Game.fscript [=[
import Ops.Twice;
struct State { value: float; enabled: bool; }
export fn Tick(n: float) -> float {
    let s: State = State(1, true);
    while (n > 0) {
        if (s.enabled) { s.value = Twice(s.value); }
        else { s.value = s.value + 1; }
        s.enabled = s.enabled == false;
        n = n - 1;
    }
    return s.value;
}
export fn Main(n) { return Tick(n) + 1; }
]=])
check("" build Ops.fscript Ops.fassembly)
check("" build Game.fscript Game.fassembly)
file(REMOVE Game.fscript Ops.fscript)
check("7" run Game.fassembly Main 3)
file(REMOVE Ops.fassembly)
check(fail run Game.fassembly Main 3)
file(WRITE Ops.fscript "export fn Other(n) { return n; }")
check("" build Ops.fscript Ops.fassembly)
check(fail run Game.fassembly Main 3)
file(WRITE Ops.fscript "import Game.Tick; export fn Twice(n) { return Tick(n); }")
check("" build Ops.fscript Ops.fassembly)
check(fail run Game.fassembly Main 3)
foreach(body "let b: bool = 1;" "if (n) { n = 0; }" "let a: float = false;" "n = true;")
    file(WRITE Bad.fscript "export fn Bad(n) { ${body} return n; }")
    check(fail build Bad.fscript Bad.fassembly)
endforeach()
file(WRITE Loop.fscript "export fn Spin(n) { while (true) { n = n + 1; } return n; }")
check("" build Loop.fscript Loop.fassembly)
check(fail run Loop.fassembly Spin 0)

file(WRITE sample.fgraph "export Color result\nresult select below x zero\nx input\nzero constant 0\nbelow less x zero\n")
check("" build sample.fgraph generated.fscript)
check("" build generated.fscript emitted.fassembly)
check("" build sample.fgraph direct.fassembly)
check("-2" run emitted.fassembly Color -2)
check("0" run direct.fassembly Color 2)
file(SHA256 emitted.fassembly emitted)
file(SHA256 direct.fassembly direct)
if(NOT emitted STREQUAL direct)
    message(FATAL_ERROR "Graph bytecode mismatch")
endif()
foreach(node "a sin a" "a sin missing" "a select x x x" "a sin x x")
    file(WRITE bad.fgraph "export Color a\nx input\n${node}\n")
    check(fail build bad.fgraph direct.fassembly)
endforeach()
check("-3" run direct.fassembly Color -3)
