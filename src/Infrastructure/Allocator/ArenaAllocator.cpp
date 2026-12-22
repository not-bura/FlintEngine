#include "ArenaAllocator.h"
#include <memory>
#include <new>

namespace FlintEngine
{
    ArenaAllocator::ArenaAllocator(void* buffer, ::size capacity) noexcept
        : m_buffer(static_cast<std::byte*>(buffer))
        , m_capacity(capacity)
    {
    }

    void* ArenaAllocator::Allocate(::size bytes, ::size alignment)
    {
        if (!m_buffer || !alignment || (alignment & (alignment - 1)) != 0)
        {
            throw std::bad_alloc();
        }

        auto _space = m_capacity - m_used;
        void* _pointer = m_buffer + m_used;
        if (!std::align(alignment, bytes, _pointer, _space))
        {
            throw std::bad_alloc();
        }
        m_used = m_capacity - _space + bytes;
        return _pointer;
    }

    void ArenaAllocator::Free(void*, ::size, ::size) noexcept
    {
    }

    ::size ArenaAllocator::Used() const noexcept
    {
        return m_used;
    }

    void ArenaAllocator::Reset() noexcept
    {
        m_used = 0;
    }
}
