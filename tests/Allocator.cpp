#include "Infrastructure/Allocator/Allocator.h"
#include <cstdint>
#include <new>

int main()
{
    using namespace FlintEngine;

    auto* _legacy = OSAllocator::Alloc(32);
    if (!_legacy)
    {
        return 1;
    }
    OSAllocator::Free(_legacy);
    OSAllocator::Free(nullptr);

    AllocatorTraits<OSAllocator> _os;
    auto* _block = _os.Allocate(128, 64);
    const auto _aligned = reinterpret_cast<std::uintptr_t>(_block) % 64 == 0;
    _os.Free(_block, 128, 64);
    if (!_aligned)
    {
        return 2;
    }

    alignas(64) ui1 _storage[128]{};
    ArenaAllocator _arena(_storage, sizeof(_storage));
    AllocatorTraits<ArenaAllocator> _traits(_arena);
    if (_traits.Allocate(1, 1) != _storage || _traits.Allocate(64, 64) != _storage + 64)
    {
        return 3;
    }
    _traits.Free(_storage + 64, 64, 64);
    if (_arena.Used() != sizeof(_storage))
    {
        return 4;
    }
    try
    {
        _traits.Allocate(1, 1);
        return 5;
    }
    catch (const std::bad_alloc&)
    {
        if (_arena.Used() != sizeof(_storage))
        {
            return 6;
        }
    }

    _arena.Reset();
    try
    {
        _traits.Allocate(1, 3);
        return 7;
    }
    catch (const std::bad_alloc&)
    {
        if (_arena.Used() != 0)
        {
            return 8;
        }
    }
    return _traits.Allocate(sizeof(_storage), 64) == _storage ? 0 : 9;
}
