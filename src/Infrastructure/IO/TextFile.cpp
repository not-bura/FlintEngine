#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "TextFile.h"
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

    UTF8Text ReadText(const Path& path)
    {
        FlintStd::ifstream _file(path.Native(), FlintStd::ios::binary);
        if (!_file)
        {
            throw FlintStd::runtime_error("Cannot open UI file");
        }
        _file.exceptions(FlintStd::ios::badbit);
        return UTF8Text(FlintStd::string(FlintStd::istreambuf_iterator<char>{ _file }, {}));
    }
}
