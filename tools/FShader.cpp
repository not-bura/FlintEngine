#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Domain/Type.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#include <process.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <cerrno>
extern char** environ;
#endif
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    struct Program
    {
        FlintEngine::UTF8String vertex, fragment;
    };

    Program Compile(FlintStd::istream& input, bool gles)
    {
        const FlintEngine::UTF8String _header = gles ? "#version 300 es\nprecision highp float;\nprecision highp int;\n"
                                         : "#version 450\n#extension GL_GOOGLE_include_directive : require\n";
        Program _program{ _header, _header };
        FlintEngine::UTF8String _parameters;
        FlintStd::set<FlintEngine::UTF8String> _names;
        FlintStd::set<FlintStd::pair<FlintEngine::UTF8String, ui4>> _slots;
        FlintEngine::UTF8String* _stage = nullptr;
        bool _version = false, _body = false, _output = false;
        ui4 _number = 0;
        const auto _error = [&](FlintEngine::UTF8String message)
        {
            throw FlintStd::runtime_error((FlintStd::to_string(_number) + ": " + message).c_str());
        };

        for (FlintEngine::UTF8String _line; FlintStd::getline(input, _line);)
        {
            ++_number;
            if (_line.ends_with('\r'))
            {
                _line.pop_back();
            }
            FlintStd::istringstream _tokens(FlintStd::NativeString(_line));
            FlintEngine::UTF8String _kind, _type, _name, _extra;
            _tokens >> _kind;
            if (!_version)
            {
                if (_kind.empty() || _kind.starts_with("//"))
                {
                    continue;
                }
                if (_kind != "fshader" || !(_tokens >> _type) || _type != "1" || _tokens >> _extra)
                {
                    _error("expected fshader 1");
                }
                _version = true;
                continue;
            }
            if (_kind == "@vertex" || _kind == "@fragment")
            {
                if (_tokens >> _extra || (_kind == "@vertex" && _stage) ||
                    (_kind == "@fragment" && (_stage != &_program.vertex || !_body)))
                {
                    _error("expected one @vertex followed by one @fragment");
                }
                if (!_stage && !_parameters.empty())
                {
                    const auto _block = gles ? _parameters : "layout(push_constant) uniform Parameters {\n" + _parameters + "};\n";
                    _program.vertex += _block;
                    _program.fragment += _block;
                }
                _stage = _kind == "@vertex" ? &_program.vertex : &_program.fragment;
                *_stage += "#line " + FlintStd::to_string(_number + 1) + "\n";
                _body = false;
                continue;
            }
            if (_stage)
            {
                if (_kind.starts_with('@') || _kind == "#version" || _line.find(")FShader\"") != FlintEngine::UTF8String::NPOS)
                {
                    _error("invalid shader directive or reserved delimiter");
                }
                *_stage += _line + '\n';
                _body |= !_kind.empty() && !_kind.starts_with("//");
                continue;
            }
            if (_kind.empty() || _kind.starts_with("//"))
            {
                continue;
            }
            ui4 _slot = 0;
            if (_kind != "param")
            {
                if (_kind != "input" && _kind != "varying" && _kind != "output")
                {
                    _error("unknown declaration " + _kind);
                }
                FlintEngine::UTF8String _index;
                _tokens >> _index;
                const auto _end = _index.Bytes() + _index.size();
                const auto _parsed = FlintStd::from_chars(_index.Bytes(), _end, _slot);
                if (_parsed.ec != FlintStd::errc{} || _parsed.ptr != _end || _slot > 31)
                {
                    _error("invalid location");
                }
            }
            if (!(_tokens >> _type >> _name) || _name.starts_with("gl_") ||
                _name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") != FlintEngine::UTF8String::NPOS ||
                (_name.front() >= '0' && _name.front() <= '9') || !_names.insert(_name).second)
            {
                _error("invalid or duplicate name " + _name);
            }
            const bool _matrix = _type == "mat4" || _type == "mat3" || _type == "mat2";
            if (!_matrix && _type != "float" && _type != "vec2" && _type != "vec3" && _type != "vec4" &&
                !(_kind == "param" && (_type == "bool" || _type == "int")))
            {
                _error("unsupported type " + _type);
            }
            const bool _flat = bool(_tokens >> _extra);
            if (_flat && (_kind != "varying" || _extra != "flat" || _tokens >> _extra))
            {
                _error("unexpected declaration suffix");
            }
            const auto _field = _type + " " + _name + ";\n";
            if (_kind == "param")
            {
                _parameters += (gles ? "uniform " : "    ") + _field;
                continue;
            }
            const ui4 _width = _matrix ? _type.back().Value() - U'0' : 1;
            for (ui4 i = 0; i < _width; ++i)
            {
                if (_slot + i > 31 || !_slots.emplace(_kind, _slot + i).second)
                {
                    _error("overlapping or out-of-range location");
                }
            }
            const auto _layout = "layout(location=" + FlintStd::to_string(_slot) + ") ";
            if (_kind == "input")
            {
                _program.vertex += _layout + "in " + _field;
            }
            else if (_kind == "output")
            {
                _program.fragment += _layout + "out " + _field;
                _output = true;
            }
            else
            {
                const auto _prefix = (gles ? FlintEngine::UTF8String{} : _layout) + (_flat ? "flat " : "");
                _program.vertex += _prefix + "out " + _field;
                _program.fragment += _prefix + "in " + _field;
            }
        }
        if (_stage != &_program.fragment || !_body || !_output || input.bad())
        {
            _error("expected output and nonempty vertex and fragment stages");
        }
        return _program;
    }

    void Write(const std::filesystem::path& path, const FlintEngine::UTF8String& text)
    {
        FlintStd::ofstream _file;
        _file.exceptions(FlintStd::ios::failbit | FlintStd::ios::badbit);
        _file.open(path, FlintStd::ios::binary);
        _file << text;
        _file.close();
    }

    enum class Target
    {
        Vulkan,
        GLES,
        DirectX,
        OpenGL,
        Metal
    };

    Target ParseTarget(FlintStd::wstring_view name)
    {
        if (name == L"vulkan")
        {
            return Target::Vulkan;
        }
        if (name == L"gles")
        {
            return Target::GLES;
        }
        if (name == L"directx" || name == L"hlsl")
        {
            return Target::DirectX;
        }
        if (name == L"opengl" || name == L"glsl")
        {
            return Target::OpenGL;
        }
        if (name == L"metal" || name == L"msl")
        {
            return Target::Metal;
        }
        throw FlintStd::invalid_argument("expected vulkan, gles, directx, opengl or metal");
    }

    void RunTool(const std::filesystem::path& tool, FlintEngine::List<FlintStd::wstring> arguments)
    {
        if (!FlintStd::filesystem::is_regular_file(tool))
        {
            throw FlintStd::runtime_error("missing " + tool.filename().string() + ", run Setup.ps1 -Target Windows");
        }
#ifdef _WIN32
        // NOTE: The Windows CRT joins argv before starting the child. Quote paths without invoking a shell.
        const auto _name = tool.filename().wstring();
        FlintEngine::List<const wchar_t*> _argv{ _name.c_str() };
        for (auto& argument : arguments)
        {
            argument = L"\"" + argument + L"\"";
            _argv.push_back(argument.c_str());
        }
        _argv.push_back(nullptr);
        const bool _failed = _wspawnv(_P_WAIT, tool.c_str(), _argv.data()) != 0;
#else
        FlintEngine::List<FlintEngine::UTF8String> _storage{ FlintStd::FromNativeString(tool.string()) };
        for (const auto& argument : arguments)
        {
            _storage.push_back(FlintStd::FromNativeString(std::filesystem::path(argument).string()));
        }
        FlintEngine::List<char*> _argv;
        for (auto& value : _storage)
        {
            _argv.push_back(value.Bytes());
        }
        _argv.push_back(nullptr);
        pid_t _pid{};
        if (posix_spawn(&_pid, tool.c_str(), nullptr, nullptr, _argv.data(), environ))
        {
            throw FlintStd::runtime_error("Cannot launch " + tool.string());
        }
        int _status{};
        pid_t _result{};
        do
        {
            _result = waitpid(_pid, &_status, 0);
        } while (_result < 0 && errno == EINTR);
        const bool _failed = _result < 0 || !WIFEXITED(_status) || WEXITSTATUS(_status) != 0;
#endif
        if (_failed)
        {
            throw FlintStd::runtime_error(tool.filename().string() + " failed");
        }
    }

    void Translate(Target target, const std::filesystem::path& source, const std::filesystem::path& directory,
                   const FlintStd::wstring& stage, const FlintEngine::UTF8String& text, bool player)
    {
#ifdef _WIN32
        const auto _compiler = std::filesystem::path(FLINT_SHADER_BIN) / L"glslc.exe";
        const auto _cross = std::filesystem::path(FLINT_SHADER_BIN) / L"spirv-cross.exe";
#else
        const std::filesystem::path _compiler(FLINT_GLSLC);
        const std::filesystem::path _cross(FLINT_CROSS);
#endif
        const auto _stem = source.stem().wstring();
        const auto _name = _stem + L"." + stage;
        const auto _extension = target == Target::DirectX ? L".hlsl" : target == Target::Metal ? L".metal" : L".glsl";
        const auto _work = directory / L".fshader" / (_name + _extension);
        FlintStd::filesystem::create_directories(_work);
        const auto _glsl = _work / _name;
        const auto _spirv = _work / L"module.spv";
        Write(_glsl, text);
        const auto _define = target == Target::DirectX ? L"-DFLINT_DIRECTX=1" :
                             target == Target::Metal ? L"-DFLINT_METAL=1" : L"-DFLINT_OPENGL=1";
        FlintEngine::List<FlintStd::wstring> _compile{ _define, L"-I", source.parent_path().wstring(), L"-I",
                                            FLINT_SHADER_PATH, _glsl.wstring(), L"-o", _spirv.wstring() };
        if (player)
        {
            _compile.emplace_back(L"-DFLINT_PLAYER=1");
        }
        RunTool(_compiler, FlintStd::move(_compile));

        FlintEngine::List<FlintStd::wstring> _args{ _spirv.wstring(), L"--output", (directory / (_name + _extension)).wstring() };
        if (target == Target::DirectX)
        {
            _args.insert(_args.end(), { L"--hlsl", L"--shader-model", player ? L"50" : L"51" });
            if (player)
            {
                _args.emplace_back(L"--remove-unused-variables");
            }
        }
        else if (target == Target::OpenGL)
        {
            _args.insert(_args.end(), { L"--version", L"450", L"--no-es", L"--fixup-clipspace",
                                        L"--glsl-emit-push-constant-as-ubo", L"--remove-unused-variables" });
        }
        else
        {
            auto _entry = L"flint_" + _stem + L"_" + stage;
            for (auto& c : _entry)
            {
                if (!(c >= L'a' && c <= L'z') && !(c >= L'A' && c <= L'Z') && !(c >= L'0' && c <= L'9'))
                {
                    c = L'_';
                }
            }
            _args.insert(_args.end(), { L"--msl", L"--msl-version", L"20100", L"--rename-entry-point",
                                         L"main", _entry, stage });
        }
        if (stage == L"vert")
        {
            // NOTE: FShader's Vulkan path already inverts clip Y for its positive-height viewport.
            _args.push_back(L"--flip-vert-y");
        }
        RunTool(_cross, FlintStd::move(_args));
        if (player && target == Target::OpenGL)
        {
            // NOTE: Validate the translated GLSL even on build hosts without a GL context.
            const auto _stage = stage == L"vert" ? L"-fshader-stage=vert" : L"-fshader-stage=frag";
            RunTool(_compiler, { L"--target-env=opengl", L"-fauto-bind-uniforms", _stage,
                                 (directory / (_name + _extension)).wstring(), L"-o", (_work / L"opengl.spv").wstring() });
        }
#ifdef _WIN32
        if (player && target == Target::DirectX)
        {
            Microsoft::WRL::ComPtr<ID3DBlob> _code, _log;
            const auto _source = directory / (_name + _extension);
            const auto _profile = stage == L"vert" ? "vs_5_0" : "ps_5_0";
            const auto _result = D3DCompileFromFile(_source.c_str(), nullptr, nullptr, "main", _profile,
                                                    D3DCOMPILE_ENABLE_STRICTNESS, 0, &_code, &_log);
            if (_log)
            {
                FlintStd::cerr << static_cast<const char*>(_log->GetBufferPointer());
            }
            if (FAILED(_result))
            {
                throw FlintStd::runtime_error("HLSL compilation failed");
            }
            Write(directory / (_name + L".dxbc"),
                  FlintEngine::UTF8String(static_cast<const char*>(_code->GetBufferPointer()), _code->GetBufferSize()));
        }
#endif
    }
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
    if (argc != 4 && (argc != 5 || std::filesystem::path(argv[4]) != "--player"))
    {
        FlintStd::cerr << "Usage: fshader <vulkan|gles|directx|opengl|metal> <source.fshader> <output directory> [--player]\n";
        return 2;
    }
    try
    {
        const auto _target = ParseTarget(std::filesystem::path(argv[1]).wstring());
        const auto _path = FlintStd::filesystem::absolute(argv[2]);
        const auto _directory = FlintStd::filesystem::absolute(argv[3]);
        FlintStd::ifstream _source(_path);
        if (!_source)
        {
            throw FlintStd::runtime_error("cannot open shader");
        }
        const auto _program = Compile(_source, _target == Target::GLES);
        FlintStd::filesystem::create_directories(_directory);
        const auto _write = [&](const FlintStd::wstring& stage, const FlintEngine::UTF8String& text)
        {
            if (_target != Target::Vulkan && _target != Target::GLES)
            {
                Translate(_target, _path, _directory, stage, text, argc == 5);
                return;
            }
            const auto _file = _directory / (_path.stem().wstring() + L"." + stage);
            Write(_file, text);
            if (_target == Target::GLES)
            {
                Write(_file.wstring() + L".inc", "R\"FShader(" + text + ")FShader\"\n");
            }
        };
        _write(L"vert", _program.vertex);
        _write(L"frag", _program.fragment);
        return 0;
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << std::filesystem::path(argv[2]).string() << ":" << error.what() << '\n';
        return 1;
    }
}
