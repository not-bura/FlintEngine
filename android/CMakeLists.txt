cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES C CXX)

set(FLINT_HOST_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/../out/build/script-host/Release/fscript.exe"
    CACHE FILEPATH "Host FlintScript compiler")
if(NOT EXISTS "${FLINT_HOST_COMPILER}")
    message(FATAL_ERROR "Build fscript on the host first or run Setup.ps1 -Target Android -Build")
endif()
set(source "${CMAKE_CURRENT_SOURCE_DIR}/../projects/Android/Game.fscript")
set(module "${CMAKE_CURRENT_BINARY_DIR}/Game.fassembly")
set(native "${CMAKE_CURRENT_BINARY_DIR}/Game.cpp")
add_custom_command(OUTPUT "${native}"
    COMMAND "${FLINT_HOST_COMPILER}" build "${source}" "${module}"
    COMMAND "${FLINT_HOST_COMPILER}" native "${module}" "${native}"
    DEPENDS "${FLINT_HOST_COMPILER}" "${source}" VERBATIM)

set(glue "${ANDROID_NDK}/sources/android/native_app_glue")
add_library(flint SHARED
    "${glue}/android_native_app_glue.c"
    ../src/Domain/UTF8/UTF8Char.cpp
    ../src/Domain/UTF8/UTF8String.cpp
    ../src/Presentation/AndroidEntry.cpp
    ../src/Presentation/Player/AndroidPlayer.cpp
    "${native}"
)
target_compile_features(flint PRIVATE cxx_std_20)
target_include_directories(flint PRIVATE ../src "${glue}")
target_link_libraries(flint PRIVATE android log)
