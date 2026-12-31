#pragma once
#include "Domain/IO/Path.h"

#include "Domain/Version.h"
#include "Domain/Std/Filesystem.h"

#define FLINT_SCRIPT_JOIN(prefix, major, minor, patch, name) prefix##_v##major##_##minor##_##patch##_##name
#define FLINT_SCRIPT_SYMBOL(prefix, major, minor, patch, name) FLINT_SCRIPT_JOIN(prefix, major, minor, patch, name)
#define FLINT_SCRIPT_NAME(prefix, name)                                                                                \
    FLINT_SCRIPT_SYMBOL(prefix, FLINT_NATIVE_MAJOR, FLINT_NATIVE_MINOR, FLINT_NATIVE_PATCH, name)
#define FLINT_SCRIPT_EXPORT(name) FLINT_SCRIPT_NAME(Flint, name)
#define FLINT_SCRIPT_TEXT_IMPL(value) #value
#define FLINT_SCRIPT_TEXT(value) FLINT_SCRIPT_TEXT_IMPL(value)

namespace FlintEngine::Script
{
    class Assembly;
    void EmitNative(const Assembly& assembly, const Path& path, bool scene = false);
    inline constexpr char NATIVE_PREFIX[] = FLINT_SCRIPT_TEXT(FLINT_SCRIPT_NAME(Flint, ));
    inline constexpr char BATCH_PREFIX[] = FLINT_SCRIPT_TEXT(FLINT_SCRIPT_NAME(FlintBatch, ));
}
