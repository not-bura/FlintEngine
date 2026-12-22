#pragma once

#include "Domain/Type.h"
#include "Infrastructure/Allocator/OSAllocator.h"

namespace FlintEngine
{
    // NOTE: Stateful allocators are borrowed and must outlive their containers.
    template <class A>
    class AllocatorTraits
    {
        A* m_allocator;

    public:
        AllocatorTraits(A& allocator) noexcept
            : m_allocator(&allocator)
        {
        }

        void* Allocate(::size bytes, ::size alignment) const
        {
            return m_allocator->Allocate(bytes, alignment);
        }

        void Free(void* pointer, ::size bytes, ::size alignment) const noexcept
        {
            m_allocator->Free(pointer, bytes, alignment);
        }
    };

    template <>
    struct AllocatorTraits<OSAllocator> : OSAllocator
    {
    };
}
