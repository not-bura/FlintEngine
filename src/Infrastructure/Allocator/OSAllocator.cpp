#include "OSAllocator.h"
#include <cstddef>
#include <new>

void* OSAllocator::Alloc(::size bytes) noexcept
{
    try
    {
        return Allocate(bytes, alignof(std::max_align_t));
    }
    catch (const std::bad_alloc&)
    {
        return nullptr;
    }
}

void OSAllocator::Free(void* pointer) noexcept
{
    Release(pointer, alignof(std::max_align_t));
}

void OSAllocator::Release(void* pointer, ::size alignment) noexcept
{
    if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    {
        ::operator delete(pointer, std::align_val_t(alignment));
        return;
    }
    ::operator delete(pointer);
}

void* OSAllocator::Allocate(::size bytes, ::size alignment)
{
    if (!alignment || (alignment & (alignment - 1)) != 0)
    {
        throw std::bad_alloc();
    }
    if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
    {
        return ::operator new(bytes, std::align_val_t(alignment));
    }
    return ::operator new(bytes);
}

void OSAllocator::Free(void* pointer, ::size, ::size alignment) noexcept
{
    Release(pointer, alignment);
}
