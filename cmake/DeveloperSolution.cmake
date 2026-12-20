# The full solution in obj remains available for tests and benchmarks.
get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
set(app_projects "")
set(engine_projects "")
set(app_targets Editor CLI Player Samples)
foreach(target IN LISTS app_targets)
    if(TARGET ${target})
        string(APPEND app_projects "    <Project Path=\"obj/${target}.vcxproj\"/>\n")
    endif()
endforeach()

list(REMOVE_ITEM targets ${app_targets} ScriptBench BenchNative ScriptJitTests JitFixtures)
list(APPEND targets ZERO_CHECK)
foreach(target IN LISTS targets)
    string(APPEND engine_projects "        <Project Path=\"obj/${target}.vcxproj\"/>\n")
endforeach()

file(CONFIGURE OUTPUT "${flint_output_dir}/FlintEngine.slnx" CONTENT [=[
<Solution>
    <Configurations>
        <BuildType Name="Debug"/>
        <BuildType Name="Release"/>
        <Platform Name="x64"/>
    </Configurations>
@app_projects@    <Folder Name="/Engine/">
@engine_projects@    </Folder>
</Solution>
]=] @ONLY)
