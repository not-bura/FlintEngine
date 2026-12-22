#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Infrastructure/IO/ToolAssets.h"
#include "WorkspaceFile.h"
#include <sstream>
#include "Infrastructure/IO/TextFile.h"

namespace FlintEngine::Editor
{
    Path DefaultLayout()
    {
        return IO::AssetDirectory(IO::ToolAsset::Editor).Join(UTF8Text("Workspace.fview"));
    }

    FlintStd::shared_ptr<const UI::Definition> LoadLayout(const Path& path)
    {
        const auto _text = IO::ReadText(path);
        FlintStd::istringstream _lines{ FlintStd::NativeString(_text.View()) };
        FlintStd::string _line, _expanded, _styles;
        while (FlintStd::getline(_lines, _line))
        {
            if (_line.ends_with('\r'))
            {
                _line.pop_back();
            }
            if (_line.starts_with("style \""))
            {
                const auto _file = _line.substr(7);
                if (!_file.ends_with(".fstyle\"") || _file.size() <= 8 ||
                    _file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != _file.size() - 8)
                {
                    throw FlintStd::runtime_error("Expected style \"Name.fstyle\"");
                }
                const auto _name = _file.substr(0, _file.size() - 1);
                const auto _sheet = IO::ReadText(path.Parent().Join(UTF8Text(_name)));
                _styles += _sheet.View();
                _styles += '\n';
                _expanded += '\n';
                continue;
            }
            const auto _start = _line.find_first_not_of(' ');
            if (_start == _line.npos || _line.compare(_start, 9, "include \"") != 0)
            {
                _expanded += _line + '\n';
                continue;
            }
            const auto _file = _line.substr(_start + 9);
            if (!_file.ends_with("\"") || !_file.starts_with("Panels/") || !_file.ends_with(".fview\"") ||
                _file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-", 7) !=
                    _file.size() - 7)
            {
                throw FlintStd::runtime_error("Expected include \"Panels/Name.fview\"");
            }
            const auto _name = _file.substr(0, _file.size() - 1);
            try
            {
                const auto _panel = IO::ReadText(path.Parent().Join(UTF8Text(_name)));
                FlintStd::istringstream _body{ FlintStd::NativeString(_panel.View()) };
                FlintStd::string _child;
                while (FlintStd::getline(_body, _child))
                {
                    if (_child.find_first_not_of(' ') != _child.npos &&
                        _child.substr(_child.find_first_not_of(' ')).starts_with("include "))
                    {
                        throw FlintStd::runtime_error("Nested includes are not supported");
                    }
                    _expanded += FlintStd::string(_start, ' ') + _child + '\n';
                }
            }
            catch (const FlintStd::exception& error)
            {
                throw FlintStd::runtime_error((_name + ": " + error.what()).c_str());
            }
        }
        return Parse(_expanded, _styles);
    }
}
