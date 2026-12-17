#include "TextFile.h"
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <windows.h>

namespace FlintEngine::IO
{
    Path ExecutableDirectory()
    {
        std::wstring _path(32768, L'\0');
        const auto _size = GetModuleFileNameW(nullptr, _path.data(), static_cast<DWORD>(_path.size()));
        if (!_size || _size >= _path.size())
        {
            throw std::runtime_error("Cannot resolve executable directory");
        }
        _path.resize(_size);
        return Path::FromNative(_path).Parent();
    }

    Utf8Text ReadText(const Path& path)
    {
        std::ifstream _file(path.Native(), std::ios::binary);
        if (!_file)
        {
            throw std::runtime_error("Cannot open UI file");
        }
        _file.exceptions(std::ios::badbit);
        return Utf8Text(std::string(std::istreambuf_iterator<char>{ _file }, {}));
    }
}
