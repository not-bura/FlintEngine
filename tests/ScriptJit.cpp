#include "Script/Jit.h"
#include <bit>
#include <chrono>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    using namespace FlintEngine::Script;
    using Clock = std::chrono::steady_clock;
    if (argc != 2)
    {
        return 1;
    }
    const auto _assembly = Assembly::Load(argv[1]);
    for (auto _name : { "TestLocal", "TestLinked", "TestBranch", "TestBatch", "Trig", "Compare", "Early", "Nested",
                        "Alias", "Unordered" })
    {
        const auto& _fn = _assembly.Find(_name);
        const auto _start = Clock::now();
        const JitFunction _compiled(_fn);
        const auto _compile = std::chrono::duration<sf8, std::micro>(Clock::now() - _start).count();
        for (auto _x : { -3.f, -0.f, 0.f, 0.5f, 1.f, 2.f, 8.f, 80.f, 81.f, 997.f })
        {
            const auto _vm = Execute(_fn, _x);
            const auto _jit = _compiled(_x);
            if (std::bit_cast<ui4>(_vm) != std::bit_cast<ui4>(_jit))
            {
                std::cerr << _name << "(" << _x << "): " << _vm << " vs " << _jit << "\n";
                return 2;
            }
        }
        std::cout << _name << " compile_us=" << _compile << "\n";
    }
    for (const auto& [_name, _maximum] : { std::pair{ "Limit", 3333332.f }, std::pair{ "Diamond", 2499997.f } })
    {
        const auto& _fn = _assembly.Find(_name);
        const JitFunction _jit(_fn);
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
            catch (const std::runtime_error& error)
            {
                if (std::string_view(error.what()) != "FlintScript instruction limit exceeded")
                {
                    return 7;
                }
            }
        }
    }
    const JitFunction _spin(_assembly.Find("Spin"));
    try
    {
        _spin(1.f);
        return 3;
    }
    catch (const std::runtime_error& error)
    {
        if (std::string_view(error.what()) != "FlintScript instruction limit exceeded")
        {
            return 4;
        }
    }
    return 0;
}
