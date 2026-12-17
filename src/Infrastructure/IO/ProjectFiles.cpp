#include "ProjectFiles.h"
#include "TextFile.h"
#include <windows.h>
#include <fstream>
#include <stdexcept>

namespace FlintEngine::IO
{
    Path ProjectFiles::RecoveryDirectory()
    {
        return ExecutableDirectory().Join(Utf8Text("Recovery"));
    }

    Utf8Text ProjectFiles::Read(const Path& path)
    {
        std::ifstream _input(path.Native(), std::ios::binary | std::ios::ate);
        const auto _length = _input.tellg();
        if (_length <= 0 || _length > 16 * 1024 * 1024)
        {
            throw std::runtime_error("Cannot read project or recovery file");
        }
        std::string _data(static_cast<size_t>(_length), '\0');
        _input.seekg(0);
        if (!_input.read(_data.data(), _length))
        {
            throw std::runtime_error("Incomplete project file");
        }
        return Utf8Text(std::move(_data));
    }

    bool ProjectFiles::Exists(const Path& path)
    {
        return std::filesystem::exists(path.Native());
    }

    void ProjectFiles::Archive(const Path& path)
    {
        auto _backup = path.Native();
        _backup += L"." + std::to_wstring(GetTickCount64()) + L".bak";
        std::filesystem::rename(path.Native(), _backup);
    }

    void ProjectFiles::Clear(const Path& path)
    {
        std::error_code _error;
        std::filesystem::remove(path.Native(), _error);
    }

    void ProjectFiles::Write(const Path& path, const Utf8Text& data, bool replace)
    {
        std::filesystem::create_directories(path.Native().parent_path());
        auto _temp = path.Native();
        _temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        const auto _file =
            CreateFileW(_temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_file == INVALID_HANDLE_VALUE)
        {
            throw std::runtime_error("Cannot create temporary project file");
        }
        DWORD _written{};
        const bool _complete =
            WriteFile(_file, data.View().data(), static_cast<DWORD>(data.View().size()), &_written, nullptr) &&
            _written == data.View().size() && FlushFileBuffers(_file);
        CloseHandle(_file);
        if (!_complete || !MoveFileExW(_temp.c_str(), path.Native().c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0))
        {
            DeleteFileW(_temp.c_str());
            throw std::runtime_error("Cannot save project. Check the filename and write permissions.");
        }
    }
}
