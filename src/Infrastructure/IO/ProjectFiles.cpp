#include "Domain/Type.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "ProjectFiles.h"
#include "Application/Scene/WorldDocument.h"
#include <iomanip>
#include <sstream>
#include <objbase.h>
#include "TextFile.h"
#include <windows.h>
#include <fstream>
#include <stdexcept>

namespace FlintEngine::IO
{
    Path ProjectFiles::CreateProject(const Path& path)
    {
        const auto _world = path.Parent().Join(UTF8Text("Assets/Worlds/Main.fworld"));
        if (Exists(path) || Exists(_world) || Exists(path.Parent().Join(UTF8Text("Config/Application.fconfig"))))
        {
            throw FlintStd::runtime_error("Choose a new project folder");
        }

        GUID _guid{};
        wchar_t _id[39]{};
        if (FAILED(CoCreateGuid(&_guid)) || !StringFromGUID2(_guid, _id, 39))
        {
            throw FlintStd::runtime_error("Cannot create world ID");
        }

        const auto _name = path.Stem();
        std::ostringstream _manifest;
        _manifest
            << "format = 1\n\nProject:\n    name = "
            << std::quoted(FlintStd::NativeString(_name.View()))
            << '\n';

        const UTF8Text _project(FlintStd::FromNativeString(_manifest.str()));
        Runtime::WorldDocument::Parse(_project).children.front().Text("name");
        Runtime::WorldDocument _document;
        _document.root.Set("format", "1");
        std::string _uuid = "\"";
        for (::size i = 1; i <= 36; ++i)
        {
            _uuid += static_cast<char>(_id[i]);
        }
        _document.root.Set("id", _uuid + "\"");
        _document.root.Set("name", "\"Main\"");
        Write(_world, _document.Write({}), false);
        try
        {
            Write(path, _project, false);
        }
        catch (...)
        {
            Clear(_world);
            throw;
        }
        return _world;
    }

    Path ProjectFiles::RecoveryDirectory()
    {
        return ExecutableDirectory().Join(UTF8Text("Recovery"));
    }

    UTF8Text ProjectFiles::Read(const Path& path)
    {
        FlintStd::ifstream _input(path.Native(), FlintStd::ios::binary | FlintStd::ios::ate);
        const auto _length = _input.tellg();
        if (_length <= 0 || _length > 16 * 1024 * 1024)
        {
            throw FlintStd::runtime_error("Cannot read project or recovery file");
        }
        UTF8String _data(static_cast<::size>(_length), '\0');
        _input.seekg(0);
        if (!_input.read(_data.Bytes(), _length))
        {
            throw FlintStd::runtime_error("Incomplete project file");
        }
        return UTF8Text(FlintStd::move(_data));
    }

    bool ProjectFiles::Exists(const Path& path)
    {
        return FlintStd::filesystem::exists(path.Native());
    }

    void ProjectFiles::Archive(const Path& path)
    {
        auto _backup = path.Native();
        _backup += L"." + FlintStd::to_wstring(GetTickCount64()) + L".bak";
        FlintStd::filesystem::rename(path.Native(), _backup);
    }

    void ProjectFiles::Clear(const Path& path)
    {
        FlintStd::error_code _error;
        FlintStd::filesystem::remove(path.Native(), _error);
    }

    void ProjectFiles::Write(const Path& path, const UTF8Text& data, bool replace)
    {
        FlintStd::filesystem::create_directories(path.Native().parent_path());
        auto _temp = path.Native();
        _temp += L"." + FlintStd::to_wstring(GetCurrentProcessId()) + L".tmp";
        const auto _file =
            CreateFileW(_temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_file == INVALID_HANDLE_VALUE)
        {
            throw FlintStd::runtime_error("Cannot create temporary project file");
        }
        DWORD _written{};
        const bool _complete =
            WriteFile(_file, data.View().data(), static_cast<DWORD>(data.View().size()), &_written, nullptr) &&
            _written == data.View().size() && FlushFileBuffers(_file);
        CloseHandle(_file);
        if (!_complete || !MoveFileExW(_temp.c_str(), path.Native().c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0))
        {
            DeleteFileW(_temp.c_str());
            throw FlintStd::runtime_error("Cannot save project. Check the filename and write permissions.");
        }
    }
}
