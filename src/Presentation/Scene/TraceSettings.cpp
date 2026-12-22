#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"

#include "TraceSettings.h"
#include <bit>
#include <fstream>
#include <stdexcept>
namespace FlintEngine::Presentation
{
    void TraceSettings::Load(const FlintStd::filesystem::path& path)
    {
        FlintStd::ifstream _file(path, FlintStd::ios::binary | FlintStd::ios::ate);
        const auto _size = _file.tellg();
        if (_size < 20 || _size > 16 * 1024 * 1024 || static_cast<size>(_size) % sizeof(ui4))
        {
            throw FlintStd::runtime_error("Invalid or missing trace kernel: " + path.string());
        }
        auto _words = FlintStd::make_shared<FlintEngine::List<ui4>>();
        _words->resize(static_cast<size>(_size) / sizeof(ui4));
        _file.seekg(0);
        if (!_file.read(reinterpret_cast<char*>(_words->data()), _size) || _words->front() != 0x07230203)
        {
            throw FlintStd::runtime_error("Expected a SPIR-V trace kernel");
        }
        kernel = FlintStd::move(_words);
    }
    TraceScene TraceSettings::Dispatch() const
    {
        if (!IsValid())
        {
            throw FlintStd::runtime_error("Invalid path tracing parameters");
        }
        const auto _view = camera.View();
        const auto& _v = _view.values;
        const auto& _p = parameters;
        const FlintEngine::Array<sf4, 28> _words{ camera.x, camera.y, camera.z, FlintStd::tan(camera.verticalFov * 0.5f),
                                          _v[0],    _v[4],    _v[8],    _p[0],
                                          _v[1],    _v[5],    _v[9],    _p[1],
                                          _v[2],    _v[6],    _v[10],   _p[2],
                                          _p[3],    _p[4],    _p[5],    _p[6],
                                          _p[7],    _p[8],    _p[9],    _p[10],
                                          0,        _p[11],   _p[12],   _p[13] };
        return { kernel, FlintStd::bit_cast<FlintEngine::Array<ui4, 28>>(_words), 24, sampleLimit };
    }
}
