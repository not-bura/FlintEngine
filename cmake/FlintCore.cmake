set(flint_core_src "${CMAKE_CURRENT_LIST_DIR}/../src")
add_library(FlintCore STATIC
    "${flint_core_src}/Domain/FTexture.cpp"
    "${flint_core_src}/Domain/IO/Path.cpp"
    "${flint_core_src}/Domain/UTF8/UTF8Text.cpp"
    "${flint_core_src}/Domain/Std/Streams.cpp"
    "${flint_core_src}/Domain/Std/Text.cpp"
    "${flint_core_src}/Domain/UTF8/UTF8String.cpp"
    "${flint_core_src}/Domain/UTF8/UTF8StringView.cpp"
    "${flint_core_src}/Infrastructure/Allocator/ArenaAllocator.cpp"
    "${flint_core_src}/Infrastructure/Allocator/OSAllocator.cpp"
)
target_compile_features(FlintCore PUBLIC cxx_std_20)
target_include_directories(FlintCore PUBLIC "${flint_core_src}")
set_target_properties(FlintCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
unset(flint_core_src)
