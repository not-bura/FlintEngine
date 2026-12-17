cmake_minimum_required(VERSION 3.22)
project(FlintEngine LANGUAGES C CXX)

set(glue "${ANDROID_NDK}/sources/android/native_app_glue")
add_library(flint SHARED
    "${glue}/android_native_app_glue.c"
    ../src/Domain/UTF8/UTF8Char.cpp
    ../src/Domain/UTF8/UTF8String.cpp
    ../src/Presentation/AndroidEntry.cpp
    ../src/Samples/AndroidSample.cpp
)
target_compile_features(flint PRIVATE cxx_std_20)
target_include_directories(flint PRIVATE ../src "${glue}")
target_link_libraries(flint PRIVATE android log)
