#include "Script/Jit.h"
#include <Windows.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <iostream>

using Clock = std::chrono::steady_clock;

template <class F> sf8 Measure(F run)
{
    std::vector<sf8> _times;
    sf4 _value{};
    for (int i = -3; i < 11; ++i)
    {
        const auto _start = Clock::now();
        _value = run(250000.f);
        const auto _elapsed = std::chrono::duration<sf8, std::nano>(Clock::now() - _start).count();
        if (i >= 0)
        {
            _times.push_back(_elapsed / 250000);
        }
    }
    std::sort(_times.begin(), _times.end());
    std::cout << std::bit_cast<ui4>(_value) << " ";
    return _times[5];
}

int main()
{
    using namespace FlintEngine::Script;
    const auto _assembly = Assembly::Load("Bench.fassembly");
    const auto _start = Clock::now();
    const auto _module =
        LoadLibraryExW(L"BenchNative.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!_module)
    {
        return 1;
    }
    std::cerr << "LoadLibrary: " << std::chrono::duration<sf8, std::micro>(Clock::now() - _start).count() << " us\n";
    for (auto _name : { "Local", "Linked", "Branch", "Mixed" })
    {
        const auto& _fn = _assembly.Find(_name);
#ifdef FLINT_SCRIPT_JIT
        const auto _begin = Clock::now();
        const JitFunction _jit(_fn);
        std::cerr << _name << " JIT " << std::chrono::duration<sf8, std::micro>(Clock::now() - _begin).count()
                  << " us\n";
#endif
        const auto _native = reinterpret_cast<sf4 (*)(sf4)>(
            GetProcAddress(_module, (FlintEngine::Script::NativePrefix + std::string(_name)).c_str()));
        if (!_native)
        {
            return 1;
        }
        for (auto _x : { -1.f, 0.f, 1.f, 2.f, 17.f, 80.f, 81.f, 999.f, 250000.f })
        {
#ifdef FLINT_SCRIPT_JIT
            if (std::bit_cast<ui4>(_jit(_x)) != std::bit_cast<ui4>(Execute(_fn, _x)))
            {
                return 5;
            }
#endif
            if (std::bit_cast<ui4>(Execute(_fn, _x)) != std::bit_cast<ui4>(_native(_x)))
            {
                return 2;
            }
        }
        std::cout << _name << " ";
        const auto _vm = Measure([&](sf4 x) { return Execute(_fn, x); });
        const auto _aot = Measure(_native);
        std::cout << _vm << " " << _aot;
#ifdef FLINT_SCRIPT_JIT
        std::cout << " ";
        const auto _elapsed = Measure(_jit);
        std::cout << _elapsed;
#endif
        std::cout << "\n";
    }
    const auto _batch = reinterpret_cast<void (*)(sf4*, ui4)>(
        GetProcAddress(_module, (std::string(FlintEngine::Script::BatchPrefix) + "Batch").c_str()));
    if (!_batch)
    {
        return 3;
    }
    const auto& _step = _assembly.Find("Batch");
    std::vector<sf4> _data(250000);
    const auto _measureBatch = [&](bool native)
    {
        std::vector<sf8> _times;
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
            const auto _elapsed = std::chrono::duration<sf8, std::nano>(Clock::now() - _start).count();
            if (i >= 0)
            {
                _times.push_back(_elapsed / _data.size());
            }
        }
        ui4 _hash = 0;
        for (auto _x : _data)
        {
            _hash = (_hash * 31u) + std::bit_cast<ui4>(_x);
        }
        std::cout << _hash << " ";
        std::sort(_times.begin(), _times.end());
        return _times[5];
    };
    std::cout << "Batch ";
    const auto _vmBatch = _measureBatch(false);
    const auto _expected = _data;
    const auto _nativeBatch = _measureBatch(true);
    if (_expected != _data)
    {
        return 4;
    }
    std::cout << _vmBatch << " " << _nativeBatch << "\n";
    FreeLibrary(_module);
}
