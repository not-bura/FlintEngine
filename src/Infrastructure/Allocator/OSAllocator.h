#pragma once

#include "Domain/Type.h"

class OSAllocator
{
    static void Release(void* pointer, ::size alignment) noexcept;

public:
    static void* Allocate(::size bytes, ::size alignment);

    static void Free(void* pointer, ::size, ::size alignment) noexcept;

    // NOTE: Legacy callers use a null return on allocation failure.
    static void* Alloc(::size bytes) noexcept;
    static void Free(void* pointer) noexcept;
};

namespace FlintEngine
{
    using ::OSAllocator;
}
