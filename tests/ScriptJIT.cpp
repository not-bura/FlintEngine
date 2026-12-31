#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Time.h"

#include "Application/Script/JIT.h"
#include <bit>
#include <chrono>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    using namespace FlintEngine;
    using namespace FlintEngine::Script;
    using Clock = FlintStd::chrono::steady_clock;
    if (argc != 2)
    {
        return 1;
    }
    const auto _assembly = Assembly::Load(Path::FromNative(std::filesystem::path(argv[1])));
    for (auto _name : { "DynamicRead", "Height" })
    {
        const auto& _fn = _assembly.Find(_name);
        const JITFunction _jit(_fn);
        const sf4 _input[]{ 2 };
        const Context _context{ _input };
        if (_jit(0, _context) != 128 || Execute(_fn, 0, _context) != 128)
        {
            return 14;
        }
        constexpr ui4 RUNS = 20000;
        const auto _start = Clock::now();
        sf4 _sum = 0;
        for (ui4 i = 0; i < RUNS; ++i)
        {
            _sum += _jit(0, _context);
        }
        const auto _time = FlintStd::chrono::duration<sf8, FlintStd::nano>(Clock::now() - _start).count();
        if (_sum != 128 * RUNS)
        {
            return 15;
        }
        FlintStd::cout << _name << " JIT_ns_per_64_reads=" << _time / RUNS << '\n';
    }
    for (bool _native : { false, true })
    {
        sf4 _values[23]{};
        _values[9] = 3;
        _values[11] = 0.25f;
        _values[12] = 5;
        _values[21] = 1;
        _values[22] = 8;
        sf4 _result[11]{};
        ui1 _keyboard[256]{};
        _keyboard['D'] = 0x80;
        _keyboard[16] = 1;
        const Context _frame{ _values, _result, _keyboard };
        const auto& _move = _assembly.Find("UpdateEntity");
        const JITFunction _direct(_move);
        const auto _id = _native ? _direct(2, _frame) : Execute(_move, 2, _frame);
        if (_id != 3 || _result[0] != 7 || _result[10] != 10 || _move.Required().named)
        {
            return 12;
        }
        const auto& _wrapper = _assembly.Find("Wrapper");
        const JITFunction _call(_wrapper);
        for (const auto& _invalid : { Context{}, _frame })
        {
            try
            {
                _native ? _call(0, _invalid) : Execute(_wrapper, 0, _invalid);
                return 13;
            }
            catch (const FlintStd::runtime_error&)
            {
            }
        }
        const sf4 _input[]{ 4 };
        sf4 _output[]{ 0 };
        const ui1 _keys[]{ 0, 1 };
        const UTF8StringView _types[]{ "Motion" };
        Context::Field _fields[]{ { "Motion", "Speed", 5 } };
        Context _context{ _input, _output, _keys, "test", _types, _fields };
        const auto& _fn = _assembly.Find("Animate");
        const JITFunction _jit(_fn);
        const auto _value = _native ? _jit(6, _context) : Execute(_fn, 6, _context);
        if (_value != 8 || _output[0] != 8 || _fields[0].value != 11)
        {
            return 10;
        }
        const auto& _bounds = _assembly.Find("Bounds");
        const JITFunction _check(_bounds);
        for (const auto _index : { -1.f, 0.5f, 1.f })
        {
            try
            {
                _native ? _check(_index, _context) : Execute(_bounds, _index, _context);
                return 11;
            }
            catch (const FlintStd::runtime_error&)
            {
            }
        }
    }
    for (auto _name : { "TestLocal", "TestLinked", "TestBranch", "TestBatch", "Trig", "Compare", "Early", "Nested",
                        "Alias", "Unordered" })
    {
        const auto& _fn = _assembly.Find(_name);
        const auto _start = Clock::now();
        const JITFunction _compiled(_fn);
        const auto _compile = FlintStd::chrono::duration<sf8, FlintStd::micro>(Clock::now() - _start).count();
        for (auto _x : { -3.f, -0.f, 0.f, 0.5f, 1.f, 2.f, 8.f, 80.f, 81.f, 997.f })
        {
            const auto _vm = Execute(_fn, _x);
            const auto _jit = _compiled(_x);
            if (FlintStd::bit_cast<ui4>(_vm) != FlintStd::bit_cast<ui4>(_jit))
            {
                FlintStd::cerr << _name << "(" << _x << "): " << _vm << " vs " << _jit << "\n";
                return 2;
            }
        }
        FlintStd::cout << _name << " compile_us=" << _compile << "\n";
    }
    for (const auto& [_name, _maximum] : { FlintStd::pair{ "Limit", 3333332.f }, FlintStd::pair{ "Diamond", 2499997.f } })
    {
        const auto& _fn = _assembly.Find(_name);
        const JITFunction _jit(_fn);
        if (_jit(_maximum) != 0 || Execute(_fn, _maximum) != 0)
        {
            return 5;
        }
        for (bool _native : { false, true })
        {
            try
            {
                if (_native)
                {
                    _jit(_maximum + 1);
                }
                else
                {
                    Execute(_fn, _maximum + 1);
                }
                return 6;
            }
            catch (const FlintStd::runtime_error& error)
            {
                if (UTF8StringView(error.what()) != "FlintScript instruction limit exceeded")
                {
                    return 7;
                }
            }
        }
    }
    const JITFunction _spin(_assembly.Find("Spin"));
    try
    {
        _spin(1.f);
        return 3;
    }
    catch (const FlintStd::runtime_error& error)
    {
        if (UTF8StringView(error.what()) != "FlintScript instruction limit exceeded")
        {
            return 4;
        }
    }
    return 0;
}
