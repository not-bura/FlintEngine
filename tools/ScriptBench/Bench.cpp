#include "Infrastructure/Script/NativeAPI.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Time.h"

#include "Application/Script/JIT.h"
#include <Windows.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <iostream>

using Clock = FlintStd::chrono::steady_clock;

template <class F> sf8 Measure(F run)
{
    FlintEngine::List<sf8> _times;
    sf4 _value{};
    for (int i = -3; i < 11; ++i)
    {
        const auto _start = Clock::now();
        _value = run(250000.f);
        const auto _elapsed = FlintStd::chrono::duration<sf8, FlintStd::nano>(Clock::now() - _start).count();
        if (i >= 0)
        {
            _times.push_back(_elapsed / 250000);
        }
    }
    FlintStd::sort(_times.begin(), _times.end());
    FlintStd::cout << FlintStd::bit_cast<ui4>(_value) << " ";
    return _times[5];
}

int main()
{
    using namespace FlintEngine;
    using namespace FlintEngine::Script;
    const auto _assembly = Assembly::Load(Path::FromUTF8(UTF8Text("Bench.fassembly")));
    const auto _start = Clock::now();
    const auto _module =
        LoadLibraryExW(L"BenchNative.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!_module)
    {
        return 1;
    }
    FlintStd::cerr << "LoadLibrary: " << FlintStd::chrono::duration<sf8, FlintStd::micro>(Clock::now() - _start).count() << " us\n";
    for (auto _name : { "Local", "Linked", "Branch", "Mixed" })
    {
        const auto& _fn = _assembly.Find(_name);
#ifdef FLINT_SCRIPT_JIT
        const auto _begin = Clock::now();
        const JITFunction _jit(_fn);
        FlintStd::cerr << _name << " JIT " << FlintStd::chrono::duration<sf8, FlintStd::micro>(Clock::now() - _begin).count()
                  << " us\n";
#endif
        const auto _native = reinterpret_cast<sf4 (*)(sf4)>(
            GetProcAddress(_module, (FlintEngine::Script::NATIVE_PREFIX + UTF8String(_name)).c_str()));
        if (!_native)
        {
            return 1;
        }
        for (auto _x : { -1.f, 0.f, 1.f, 2.f, 17.f, 80.f, 81.f, 999.f, 250000.f })
        {
#ifdef FLINT_SCRIPT_JIT
            if (FlintStd::bit_cast<ui4>(_jit(_x)) != FlintStd::bit_cast<ui4>(Execute(_fn, _x)))
            {
                return 5;
            }
#endif
            if (FlintStd::bit_cast<ui4>(Execute(_fn, _x)) != FlintStd::bit_cast<ui4>(_native(_x)))
            {
                return 2;
            }
        }
        FlintStd::cout << _name << " ";
        const auto _vm = Measure([&](sf4 x) { return Execute(_fn, x); });
        const auto _aot = Measure(_native);
        FlintStd::cout << _vm << " " << _aot;
#ifdef FLINT_SCRIPT_JIT
        FlintStd::cout << " ";
        const auto _elapsed = Measure(_jit);
        FlintStd::cout << _elapsed;
#endif
        FlintStd::cout << "\n";
    }
    const auto _batch = reinterpret_cast<void (*)(sf4*, ui4)>(
        GetProcAddress(_module, (UTF8String(FlintEngine::Script::BATCH_PREFIX) + "Batch").c_str()));
    if (!_batch)
    {
        return 3;
    }
    const auto& _step = _assembly.Find("Batch");
    auto _data = FlintEngine::List<sf4>::WithSize(250000);
    const auto _measureBatch = [&](bool native)
    {
        FlintEngine::List<sf8> _times;
        for (int i = -3; i < 11; ++i)
        {
            for (ui4 j = 0; j < _data.size(); ++j)
            {
                _data[j] = j * 0.125f;
            }
            const auto _start = Clock::now();
            if (native)
            {
                _batch(_data.data(), static_cast<ui4>(_data.size()));
            }
            else
            {
                for (auto& _x : _data)
                {
                    _x = Execute(_step, _x);
                }
            }
            const auto _elapsed = FlintStd::chrono::duration<sf8, FlintStd::nano>(Clock::now() - _start).count();
            if (i >= 0)
            {
                _times.push_back(_elapsed / _data.size());
            }
        }
        ui4 _hash = 0;
        for (auto _x : _data)
        {
            _hash = (_hash * 31u) + FlintStd::bit_cast<ui4>(_x);
        }
        FlintStd::cout << _hash << " ";
        FlintStd::sort(_times.begin(), _times.end());
        return _times[5];
    };
    FlintStd::cout << "Batch ";
    const auto _vmBatch = _measureBatch(false);
    const auto _expected = _data;
    const auto _nativeBatch = _measureBatch(true);
    if (_expected != _data)
    {
        return 4;
    }
    FlintStd::cout << _vmBatch << " " << _nativeBatch << "\n";
    FreeLibrary(_module);
}
