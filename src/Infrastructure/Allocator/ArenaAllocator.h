#pragma once

#include "Domain/Type.h"
#include <cstddef>

namespace FlintEngine
{
    class ArenaAllocator final
    {
        std::byte* m_buffer;
        ::size m_capacity;
        ::size m_used = 0;

    public:
        ArenaAllocator(void* buffer, ::size capacity) noexcept;

        ArenaAllocator(const ArenaAllocator&) = delete;
        ArenaAllocator& operator = (const ArenaAllocator&) = delete;

        void* Allocate(::size bytes, ::size alignment);

        void Free(void*, ::size, ::size) noexcept;

        constexpr ::size Used() const noexcept
        {
            return m_used;
        }

        // NOTE: Destroy all owners before reusing their storage.
        void Reset() noexcept;
    };
}
