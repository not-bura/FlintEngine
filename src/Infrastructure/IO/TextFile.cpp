#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "TextFile.h"
#include "Application/Scene/WorldDocument.h"
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <windows.h>

namespace FlintEngine::IO
{
    Path ExecutableDirectory()
    {
        FlintStd::wstring _path(32768, L'\0');
        const auto _size = GetModuleFileNameW(nullptr, _path.data(), static_cast<DWORD>(_path.size()));
        if (!_size || _size >= _path.size())
        {
            throw FlintStd::runtime_error("Cannot resolve executable directory");
        }
        _path.resize(_size);
        return Path::FromNative(_path).Parent();
    }

    Path StartupWorld(const Path& path)
    {
        if (_wcsicmp(path.Native().extension().c_str(), L".flint") != 0)
        {
            return path;
        }
        const auto _data = ReadText(path);
        if (_data.View().starts_with("FlintProject"))
        {
            return path;
        }
        const auto _project = Runtime::WorldDocument::Parse(_data);
        if (_project.children.size() != 1 || _project.children.front().type != "Project")
        {
            throw FlintStd::runtime_error("Expected Project block");
        }
        _project.children.front().Text("name");
        const auto _config = path.Parent().Join(UTF8Text("Config/Application.fconfig"));
        UTF8Text _relative("Assets/Worlds/Main.fworld");
        if (FlintStd::filesystem::exists(_config.Native()))
        {
            const auto _application = Runtime::WorldDocument::Parse(ReadText(_config));
            for (const auto& block : _application.children)
            {
                if (block.type == "Startup" && block.Find("world"))
                {
                    _relative = UTF8Text(FlintStd::FromNativeString(block.Text("world")));
                }
            }
        }
        const auto _target = path.Parent().Join(_relative);
        const auto _source = Path::FromUTF8(_relative);
        const auto _local = _source.Native().lexically_normal();
        if (_local.empty() || *_local.begin() == L".." || _local.extension() != L".fworld")
        {
            throw FlintStd::runtime_error("Expected a project-relative .fworld path");
        }
        return _target;
    }

    UTF8Text ReadText(const Path& path)
    {
        FlintStd::ifstream _file(path.Native(), FlintStd::ios::binary);
        if (!_file)
        {
            throw FlintStd::runtime_error("Cannot open text file");
        }
        _file.exceptions(FlintStd::ios::badbit);
        return UTF8Text(UTF8String(FlintStd::istreambuf_iterator<char>{ _file }, {}));
    }
}
