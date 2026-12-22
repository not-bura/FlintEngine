#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Presentation/Editor/ComponentCatalog.h"
#include "Presentation/Editor/Docking.h"
#include "Presentation/Editor/Menu.h"
#include "Batch.h"
#include "Domain/Version.h"
#include "SceneReport.h"
#include "Runtime/WorldTransforms.h"
#include <windows.h>
#include "Infrastructure/IO/ProjectFiles.h"
#include "Presentation/Editor/Commands.h"
#include "Infrastructure/IO/TextFile.h"
#include "Presentation/Editor/WorkspaceFile.h"
#include <iostream>

namespace
{
    using namespace FlintEngine;

    FlintStd::string CommandId(FlintStd::wstring_view value)
    {
        if (value.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") != value.npos)
        {
            return {};
        }
        FlintStd::string _id;
        for (const auto character : value)
        {
            _id.push_back(static_cast<char>(character));
        }
        return _id;
    }

    UTF8Text Argument(const wchar_t* value)
    {
        const int _length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, nullptr, 0, nullptr, nullptr);
        if (!_length)
        {
            throw FlintStd::invalid_argument("Invalid command argument");
        }
        FlintStd::string _bytes(_length, '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1, _bytes.Bytes(), _length, nullptr, nullptr);
        _bytes.pop_back();
        return UTF8Text(FlintStd::move(_bytes));
    }

    void Usage(FlintStd::ostream& output)
    {
        output << "Flint Engine CLI\n"
               << "  CLI ui check [file.fview]   Validate the layout, menus and docking\n"
               << "  CLI ui tree  [file.fview]   Print the element tree\n"
               << "  CLI scene check file.flint  Validate a scene and print JSON\n"
               << "  CLI command list | run ID [file]   List commands or run a CLI operation\n"
               << "  CLI scene edit input.flint output.flint ID...   Edit a new copy\n"
               << "  CLI scene inspect file.flint    List entities, components and world matrices\n"
               << "  Edits: select ID | add-component TYPE | remove-component TYPE\n"
               << "         position X Y Z | rotation X Y Z | scale X Y Z\n"
               << "  CLI --version            Show engine and format versions\n"
               << "  CLI --help               Show usage\n";
    }

    void PrintTree(const UI::Definition& source)
    {
        FlintEngine::List<size> _depths;
        _depths.reserve(source.elements.size());
        for (const auto& node : source.elements)
        {
            const auto _depth = node.parent == UI::Index{} ? 0 : _depths.at(node.parent.value) + 1;
            _depths.push_back(_depth);
            FlintStd::cout << FlintStd::string(_depth * 4, ' ') << source.Get(node.type);
            if (node.id.value)
            {
                FlintStd::cout << '#' << source.Get(node.id);
            }
            for (ui4 i = 0; i < node.classCount; ++i)
            {
                FlintStd::cout << '.' << source.Get(source.classes[node.classStart + i]);
            }
            FlintStd::cout << '\n';
        }
    }
}

int FlintEngine::Editor::RunBatch(int count, wchar_t** args)
{
    using namespace FlintEngine::Editor;
    if (count == 2 && FlintStd::wstring_view(args[1]) == L"--version")
    {
        FlintStd::cout << "FlintEngine " << EngineVersion.ToString() << " | FlintScript " << ScriptVersion.ToString()
                  << " | Assembly " << AssemblyVersion.ToString() << " | Project " << ProjectVersion.ToString()
                  << " | Native ABI " << NativeVersion.ToString() << " | Scene report " << SceneReportVersion.ToString()
                  << " | Shortcuts " << ShortcutsVersion.ToString() << " | Shortcut user " << ShortcutUserVersion.ToString()
                  << '\n';
        return 0;
    }
    if (count == 1 || (count == 2 && FlintStd::wstring_view(args[1]) == L"--help"))
    {
        Usage(FlintStd::cout);
        return 0;
    }
    FlintEngine::Path _path;
    try
    {
        if (count < 3)
        {
            Usage(FlintStd::cerr);
            return 2;
        }
        const FlintStd::wstring_view _group(args[1]);
        const FlintStd::wstring_view _verb(args[2]);
        const auto _commands = LoadCommands();
        if (_group == L"command" && _verb == L"list" && count == 3)
        {
            for (const auto& [id, action] : _commands)
            {
                FlintStd::cout << id << '\t' << (IsQuery(action) ? "query" : IsEdit(action) ? "edit" : "window") << '\n';
            }
            return 0;
        }

        if (_group == L"scene" && _verb == L"edit")
        {
            if (count < 6)
            {
                Usage(FlintStd::cerr);
                return 2;
            }
            _path = Path::FromNative(args[3]);
            auto _session = SceneSession::Restore(IO::ReadText(_path));
            for (int i = 5; i < count; ++i)
            {
                const auto _id = CommandId(args[i]);
                const auto _entry = _commands.find(_id);
                if (_entry == _commands.end() || !IsEdit(_entry->second))
                {
                    FlintStd::cerr << "Expected scene edit: " << _id << '\n';
                    return 2;
                }
                const auto _arity = Actions[static_cast<size>(_entry->second)].arguments;
                if (_arity > static_cast<ui4>(count - i - 1))
                {
                    FlintStd::cerr << "Missing arguments for " << _id << '\n';
                    return 2;
                }
                FlintEngine::List<UTF8Text> _args;
                _args.reserve(_arity);
                for (ui4 j = 0; j < _arity; ++j)
                {
                    _args.push_back(Argument(args[++i]));
                }
                if (!ApplyEdit(_session, _entry->second, _args, Components()))
                {
                    FlintStd::cerr << "Unavailable edit: " << _id << '\n';
                    return 1;
                }
            }
            Runtime::WorldTransforms{}.Update(_session.Objects());
            _path = Path::FromNative(FlintStd::filesystem::absolute(args[4]));
            IO::ProjectFiles{}.Write(_path, _session.Snapshot(), false);
            FlintStd::cout << "{\"version\":\"" << SceneReportVersion.ToString() << "\",\"objects\":" << _session.Objects().size()
                      << "}\n";
            return 0;
        }

        const bool _run = _group == L"command" && _verb == L"run" && count >= 4;
        const int _file = _run ? 4 : 3;
        FlintStd::string _id;
        if (_run)
        {
            _id = CommandId(args[3]);
        }
        else if (_group == L"ui" || _group == L"scene")
        {
            _id = CommandId(_group);
            _id += "-";
            _id += CommandId(_verb);
        }
        const auto _found = _commands.find(_id);
        if (_found == _commands.end() || !IsQuery(_found->second) || count > _file + 1 ||
            ((_found->second == Action::SceneCheck || _found->second == Action::SceneInspect) && count == _file))
        {
            Usage(FlintStd::cerr);
            return 2;
        }
        _path = count > _file ? FlintEngine::Path::FromNative(args[_file]) : DefaultLayout();
        if (_found->second == Action::SceneInspect)
        {
            InspectScene(SceneSession::Restore(IO::ReadText(_path)), FlintStd::cout);
            return 0;
        }
        if (_found->second == Action::SceneCheck)
        {
            const auto _session = SceneSession::Restore(FlintEngine::IO::ReadText(_path));
            Runtime::WorldTransforms{}.Update(_session.Objects());
            FlintStd::cout << "{\"version\":\"" << SceneReportVersion.ToString() << "\",\"objects\":" << _session.Objects().size()
                      << "}\n";
            return 0;
        }

        const auto _definition = LoadLayout(_path);
        UI::Tree _tree(_definition);
        Docking _docking(*_definition, _tree);
        MenuBar _menu(*_definition, _tree, _commands);
        if (_found->second == Action::UITree)
        {
            PrintTree(*_definition);
        }
        else
        {
            FlintStd::cout << "OK: " << _definition->elements.size() << " elements\n";
        }
        return 0;
    }
    catch (const FlintStd::invalid_argument& error)
    {
        FlintStd::cerr << error.what() << '\n';
        return 2;
    }
    catch (const FlintStd::exception& error)
    {
        const auto _name = _path.ToUTF8();
        FlintStd::cerr << _name.View() << ": " << error.what() << '\n';
        return 1;
    }
}
