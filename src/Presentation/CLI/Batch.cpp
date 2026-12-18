#include "Presentation/Editor/Docking.h"
#include "Presentation/Editor/Menu.h"
#include "Batch.h"
#include "Infrastructure/IO/ProjectFiles.h"
#include "Presentation/Editor/Commands.h"
#include "Infrastructure/IO/TextFile.h"
#include "Presentation/Editor/WorkspaceFile.h"
#include <iostream>

namespace
{
    using namespace FlintEngine;

    std::string CommandId(std::wstring_view value)
    {
        if (value.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") != value.npos)
        {
            return {};
        }
        std::string _id;
        for (const auto character : value)
        {
            _id.push_back(static_cast<char>(character));
        }
        return _id;
    }

    void Usage(std::ostream& output)
    {
        output << "Flint Engine CLI\n"
               << "  CLI ui check [file.ui]   Validate the layout, menus and docking\n"
               << "  CLI ui tree  [file.ui]   Print the element tree\n"
               << "  CLI scene check file.flint  Validate a scene and print JSON\n"
               << "  CLI command list | run ID [file]   List commands or run a CLI operation\n"
               << "  CLI scene edit input.flint output.flint ID...   Edit a new copy\n"
               << "  CLI --help               Show usage\n";
    }

    void PrintTree(const UI::Definition& source)
    {
        std::vector<size> _depths;
        _depths.reserve(source.elements.size());
        for (const auto& node : source.elements)
        {
            const auto _depth = node.parent == UI::Index{} ? 0 : _depths.at(node.parent.value) + 1;
            _depths.push_back(_depth);
            std::cout << std::string(_depth * 4, ' ') << source.Get(node.type);
            if (node.id.value)
            {
                std::cout << '#' << source.Get(node.id);
            }
            for (ui4 i = 0; i < node.classCount; ++i)
            {
                std::cout << '.' << source.Get(source.classes[node.classStart + i]);
            }
            std::cout << '\n';
        }
    }
}

int FlintEngine::Editor::RunBatch(int count, wchar_t** args)
{
    using namespace FlintEngine::Editor;
    if (count == 1 || (count == 2 && std::wstring_view(args[1]) == L"--help"))
    {
        Usage(std::cout);
        return 0;
    }
    FlintEngine::Path _path;
    try
    {
        if (count < 3)
        {
            Usage(std::cerr);
            return 2;
        }
        const std::wstring_view _group(args[1]);
        const std::wstring_view _verb(args[2]);
        const auto _commands = LoadCommands();
        if (_group == L"command" && _verb == L"list" && count == 3)
        {
            for (const auto& [id, action] : _commands)
            {
                std::cout << id << '\t' << (IsQuery(action) ? "query" : IsEdit(action) ? "edit" : "window") << '\n';
            }
            return 0;
        }

        if (_group == L"scene" && _verb == L"edit")
        {
            if (count < 6)
            {
                Usage(std::cerr);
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
                    std::cerr << "Expected scene edit: " << _id << '\n';
                    return 2;
                }
                if (!ApplyEdit(_session, _entry->second))
                {
                    std::cerr << "Unavailable edit: " << _id << '\n';
                    return 1;
                }
            }
            _path = Path::FromNative(std::filesystem::absolute(args[4]));
            IO::ProjectFiles{}.Write(_path, _session.Snapshot(), false);
            std::cout << "{\"version\":1,\"objects\":" << _session.Objects().size() << "}\n";
            return 0;
        }

        const bool _run = _group == L"command" && _verb == L"run" && count >= 4;
        const int _file = _run ? 4 : 3;
        std::string _id;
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
            (_found->second == Action::SceneCheck && count == _file))
        {
            Usage(std::cerr);
            return 2;
        }
        _path = count > _file ? FlintEngine::Path::FromNative(args[_file]) : DefaultLayout();
        if (_found->second == Action::SceneCheck)
        {
            const auto _session = SceneSession::Restore(FlintEngine::IO::ReadText(_path));
            std::cout << "{\"version\":1,\"objects\":" << _session.Objects().size() << "}\n";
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
            std::cout << "OK: " << _definition->elements.size() << " elements\n";
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        const auto _name = _path.ToUTF8();
        std::cerr << _name.View() << ": " << error.what() << '\n';
        return 1;
    }
}
