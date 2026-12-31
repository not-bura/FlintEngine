#include "Application/Script/Compiler.h"
#include "Infrastructure/Script/NativeAPI.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Domain/Script/Assembly.h"
#include "Application/Script/JIT.h"
#include "Domain/Script/Graph/Graph.h"
#include "Domain/Script/ParseFloat.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    using namespace FlintEngine;
    using namespace FlintEngine::Script;

    const auto _path = [](const char* value) { return Path::FromNative(std::filesystem::path(value)); };

    if (argc == 2 && UTF8StringView(argv[1]) == "--version")
    {
        FlintStd::cout
            << "FlintScript " << FlintEngine::SCRIPT_VERSION.ToString()
            << " | Assembly " << FlintEngine::ASSEMBLY_VERSION.ToString()
            << " | Native ABI " << FlintEngine::NATIVE_VERSION.ToString()
            << '\n';

        return 0;
    }

    try
    {
        if (argc == 4 && UTF8StringView(argv[1]) == "pack")
        {
            Assembly::Package(_path(argv[2]), _path(argv[3]));
            return 0;
        }

        if (argc == 4 && (UTF8StringView(argv[1]) == "native" || UTF8StringView(argv[1]) == "scene-native"))
        {
            EmitNative(Assembly::Load(_path(argv[2])), _path(argv[3]), UTF8StringView(argv[1]) == "scene-native");
            return 0;
        }

        if (argc == 4 && UTF8StringView(argv[1]) == "build")
        {
            const auto _source = _path(argv[2]);
            const auto _output = _path(argv[3]);
            const auto _length = FlintStd::filesystem::file_size(_source.Native());
            const bool _graph = _source.Native().extension() == ".fgraph";
            const bool _emitSource = _graph && _output.Native().extension() == ".fscript";

            if ((!_graph && _source.Native().extension() != ".fscript") ||
                (!_emitSource && _output.Native().extension() != ".fassembly") || _length > MAX_BYTES)
            {
                throw FlintStd::runtime_error(
                    "Expected .fscript or .fgraph -> .fassembly, or .fgraph -> .fscript (max 1 MiB)");
            }

            FlintStd::ifstream _input(_source.Native(), FlintStd::ios::binary);
            _input.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);

            UTF8String _text(_length, ' ');

            _input.read(_text.Bytes(), _text.size());
            if (_graph)
            {
                _text = LowerGraph(_text);
            }

            auto _bytes = Compile(_text);
            if (_emitSource)
            {
                _bytes = FlintStd::move(_text);
            }

            FlintStd::ofstream _file(_output.Native(), FlintStd::ios::binary);
            _file.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
            _file.write(_bytes.Bytes(), _bytes.size());
            _file.close();

            return 0;
        }

        if (argc == 5 && (UTF8StringView(argv[1]) == "run" || UTF8StringView(argv[1]) == "jit"))
        {
            const auto _assembly = Assembly::Load(_path(argv[2]));
            const UTF8StringView _arg(argv[4]);
            sf4 _value{};
            const auto _end = _arg.data() + _arg.size();
            const auto _result = ParseFloat(_arg.data(), _end, _value);

            if (_result.ec == FlintStd::errc{} && _result.ptr == _end)
            {
                if (UTF8StringView(argv[1]) == "jit")
                {
#ifdef FLINT_SCRIPT_JIT
                    FlintStd::cout << JITFunction(_assembly.Find(argv[3]))(_value) << FlintStd::endl;
                    return 0;
#else
                    throw FlintStd::runtime_error("Build with FLINT_SCRIPT_JIT=ON");
#endif
                }

                FlintStd::cout << Execute(_assembly.Find(argv[3]), _value) << '\n';
                return 0;
            }
        }

        throw FlintStd::runtime_error(
            "fscript build source.fscript|source.fgraph output.fassembly | native|scene-native file.fassembly output.cpp | "
            "run|jit file.fassembly name number | pack file.fassembly folder");
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << error.what() << '\n';
        return 1;
    }
}
