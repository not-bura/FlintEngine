#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Infrastructure/IO/ToolAssets.h"
#include <algorithm>
#include "Commands.h"
#include "Infrastructure/IO/TextFile.h"
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Editor
{
    Commands LoadCommands(const Path& directory)
    {
        Commands _commands;
        for (const auto& info : Actions)
        {
            if (!info.builtin.empty())
            {
                _commands.emplace(info.builtin, info.action);
            }
        }
        if (!FlintStd::filesystem::exists(directory.Native()))
        {
            return _commands;
        }
        for (const auto& file : FlintStd::filesystem::directory_iterator(directory.Native()))
        {
            if (!file.is_regular_file() || file.path().extension() != ".command")
            {
                continue;
            }
            const auto _path = Path::FromNative(file.path());
            const auto _text = IO::ReadText(_path);
            FlintStd::istringstream _lines{ FlintStd::NativeString(_text.View()) };
            FlintStd::string _line;
            ui4 _number = 0;
            while (FlintStd::getline(_lines, _line))
            {
                ++_number;
                FlintStd::istringstream _fields(FlintStd::NativeString(_line));
                FlintStd::string _id, _operation, _extra;
                if (!(_fields >> _id) || _id.starts_with('#'))
                {
                    continue;
                }
                _fields >> _operation;
                const auto _info = FlintStd::ranges::find(Actions, _operation, &ActionInfo::operation);
                if (_operation.empty() || _fields >> _extra || _id.starts_with("show-") ||
                    _id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != FlintStd::string::npos ||
                    _info == FlintStd::end(Actions) || !_commands.emplace(_id, _info->action).second)
                {
                    const auto _name = _path.ToUTF8();
                    throw FlintStd::runtime_error((FlintStd::string(_name.View()) + ":" + FlintStd::to_string(_number) +
                                             ": invalid or duplicate command " + _id).c_str());
                }
            }
        }
        return _commands;
    }

    Commands LoadCommands()
    {
        return LoadCommands(IO::AssetDirectory(IO::ToolAsset::Command));
    }
}
