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
        if (!std::filesystem::exists(directory.Native()))
        {
            return _commands;
        }
        for (const auto& file : std::filesystem::directory_iterator(directory.Native()))
        {
            if (!file.is_regular_file() || file.path().extension() != ".command")
            {
                continue;
            }
            const auto _path = Path::FromNative(file.path());
            const auto _text = IO::ReadText(_path);
            std::istringstream _lines{ std::string(_text.View()) };
            std::string _line;
            ui4 _number = 0;
            while (std::getline(_lines, _line))
            {
                ++_number;
                std::istringstream _fields(_line);
                std::string _id, _operation, _extra;
                if (!(_fields >> _id) || _id.starts_with('#'))
                {
                    continue;
                }
                _fields >> _operation;
                const auto _info = std::ranges::find(Actions, _operation, &ActionInfo::operation);
                if (_operation.empty() || _fields >> _extra || _id.starts_with("show-") ||
                    _id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos ||
                    _info == std::end(Actions) || !_commands.emplace(_id, _info->action).second)
                {
                    const auto _name = _path.ToUTF8();
                    throw std::runtime_error(std::string(_name.View()) + ":" + std::to_string(_number) +
                                             ": invalid or duplicate command " + _id);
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
