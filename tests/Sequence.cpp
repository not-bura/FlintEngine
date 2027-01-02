#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Type.h"
#include "Infrastructure/Allocator/Allocator.h"

using FlintEngine::Span;

static_assert(FlintEngine::List<int>().empty());
static_assert(FlintEngine::List<int>().data() == nullptr);
static_assert(FlintEngine::List<int>().Capacity() == 0);

namespace FlintEngine
{
    struct AllocationCounter
    {
        ::size bytes = 0;
    };

    template <> struct AllocatorTraits<AllocationCounter>
    {
        AllocationCounter* counter;

        AllocatorTraits(AllocationCounter& owner) noexcept
            : counter(&owner)
        {
        }

        void* Allocate(::size bytes, ::size alignment) const
        {
            auto* _data = OSAllocator::Allocate(bytes, alignment);
            counter->bytes += bytes;
            return _data;
        }

        void Free(void* pointer, ::size bytes, ::size alignment) const noexcept
        {
            counter->bytes -= bytes;
            OSAllocator::Free(pointer, bytes, alignment);
        }
    };
}

namespace
{
    static_assert(FlintStd::same_as<FlintEngine::List<ui4>, FlintEngine::List<ui4, FlintEngine::OSAllocator>>);
    static_assert(FlintStd::same_as<FlintEngine::Array<ui4>,
                                   FlintEngine::Array<ui4, FlintEngine::DYNAMIC_EXTENT, FlintEngine::OSAllocator>>);
    static_assert(sizeof(FlintEngine::List<ui4>) == sizeof(ui4*) + 2 * sizeof(::size));
    static_assert(!FlintStd::is_constructible_v<FlintEngine::List<ui4, FlintEngine::ArenaAllocator>>);
    constexpr FlintEngine::Array VALUES{ 2, 4, 6 };
    constexpr FlintEngine::Array<si4, 3> PARTIAL{ 2, 4 };
    constexpr auto COPY = PARTIAL;
    static_assert(!std::is_aggregate_v<decltype(PARTIAL)>);
    static_assert(std::is_trivially_copyable_v<decltype(PARTIAL)>);
    static_assert(FlintEngine::Array<ui1, 2>{ 0, 255 }[1] == 255);
    static_assert(COPY[0] == 2 && COPY[1] == 4 && COPY[2] == 0);
    static_assert(VALUES.at(1) == 4);
    static_assert(Span(VALUES).Length() == VALUES.size());
    static_assert(Span(VALUES).subspan(1, 2).Pointer() == VALUES.data() + 1);
    static_assert(Span(VALUES).subspan<1, 2>().back() == 6);
    static_assert(!FlintStd::is_constructible_v<Span<si4>, const FlintEngine::List<si4>&>);

    struct Tracked
    {
        si4& live;
        bool fail;

        Tracked(si4& count, bool reject)
            : live(count)
            , fail(reject)
        {
            ++live;
        }

        Tracked(const Tracked& source)
            : live(source.live)
            , fail(source.fail)
        {
            if (fail)
            {
                throw FlintStd::runtime_error("copy");
            }
            ++live;
        }

        ~Tracked()
        {
            --live;
        }
    };
}

int main()
{
    try
    {
        const FlintEngine::Array<si4, 2> _overflow{ 1, 2, 3 };
        return 20;
    }
    catch (const std::length_error&)
    {
    }

    FlintEngine::AllocationCounter _first;
    FlintEngine::AllocationCounter _second;
    {
        using Counted = FlintEngine::List<ui4, FlintEngine::AllocationCounter>;
        Counted _source({ 1, 2, 3 }, _first);
        Counted _target(_second);
        _target = _source;
        _target.reserve(16);
        if (_first.bytes != 3 * sizeof(ui4) || _second.bytes != 16 * sizeof(ui4))
        {
            return 13;
        }
        _source = FlintStd::move(_target);
        if (_first.bytes || FlintStd::erase(_source, 2u) != 1 || _source.Count() != 2)
        {
            return 14;
        }
    }
    if (_first.bytes || _second.bytes)
    {
        return 15;
    }

    struct alignas(64) Block
    {
        ui4 value;
    };

    alignas(64) ui1 _storage[512]{};
    FlintEngine::ArenaAllocator _arena(_storage + 1, sizeof(_storage) - 1);
    si4 _arenaLive = 0;
    {
        FlintEngine::Array<Block, FlintEngine::DYNAMIC_EXTENT, FlintEngine::ArenaAllocator> _blocks(2, _arena);
        if (_blocks.Length() != 2 || static_cast<void*>(_blocks.Pointer()) != _storage + 64 || _blocks[0].value != 0)
        {
            return 6;
        }

        FlintEngine::List<Tracked, FlintEngine::ArenaAllocator> _items(1, _arena);
        if (_items.Count() != 0 || _items.Capacity() != 1)
        {
            return 7;
        }
        _items.emplace_back(_arenaLive, false);
        _items.Add(_items.front());
        const auto _used = _arena.Used();
        try
        {
            _items.reserve(1024);
            return 8;
        }
        catch (const std::bad_alloc&)
        {
            if (_arena.Used() != _used || _items.Count() != 2 || _arenaLive != 2)
            {
                return 9;
            }
        }
        auto _owner = FlintStd::move(_items);
        if (_owner.Count() != 2 || _items.Count() != 0)
        {
            return 10;
        }
    }
    if (_arenaLive || !_arena.Used())
    {
        return 11;
    }
    _arena.Reset();
    FlintEngine::Array<Block, FlintEngine::DYNAMIC_EXTENT, FlintEngine::ArenaAllocator> _reused(1, _arena);
    if (static_cast<void*>(_reused.Pointer()) != _storage + 64)
    {
        return 12;
    }

    FlintEngine::List<si4> _numbers{ 1, 3 };
    _numbers.push_back(_numbers.front());
    _numbers.insert(_numbers.begin() + 1, 2);
    Span _view(_numbers);
    _view.subspan(2).front() = 4;
    if (FlintStd::erase(_numbers, 1) != 2 || _numbers != FlintEngine::List<si4>{ 2, 4 })
    {
        return 1;
    }

    auto _copy = _numbers;
    _copy.resize(4);
    if (_copy.back() != 0 || _numbers.size() != 2)
    {
        return 2;
    }

    FlintEngine::List<FlintStd::unique_ptr<si4>> _owned;
    _owned.push_back(FlintStd::make_unique<si4>(7));
    _owned.reserve(8);
    auto _moved = FlintStd::move(_owned);
    if (!_owned.empty() || *_moved.front() != 7)
    {
        return 3;
    }

    si4 _live = 0;
    {
        FlintEngine::List<Tracked> _items;
        _items.reserve(2);
        _items.emplace_back(_live, false);
        _items.emplace_back(_live, true);
        try
        {
            _items.reserve(4);
            return 4;
        }
        catch (const FlintStd::runtime_error&)
        {
            if (_live != 2 || _items.size() != 2 || _items.capacity() != 2)
            {
                return 5;
            }
        }
    }
    return _live;
}
