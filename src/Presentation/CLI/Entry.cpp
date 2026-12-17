#include "Presentation/Editor/WorkspaceFile.h"
#include <iostream>

namespace
{
    using namespace FlintEngine;

    void Usage(std::ostream& output)
    {
        output << "Flint Engine CLI\n"
               << "  CLI ui check [file.ui]   Validate the layout, menus and docking\n"
               << "  CLI ui tree  [file.ui]   Print the element tree\n"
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

int wmain(int count, wchar_t** args)
{
    using namespace FlintEngine::Editor;
    if (count == 1 || (count == 2 && std::wstring_view(args[1]) == L"--help"))
    {
        Usage(std::cout);
        return 0;
    }
    if (count < 3 || count > 4 || std::wstring_view(args[1]) != L"ui" ||
        (std::wstring_view(args[2]) != L"check" && std::wstring_view(args[2]) != L"tree"))
    {
        Usage(std::cerr);
        return 2;
    }

    FlintEngine::Path _path;
    try
    {
        _path = count == 4 ? FlintEngine::Path::FromNative(args[3]) : DefaultLayout();
        const auto _definition = LoadLayout(_path);
        SceneSession _session;
        Workspace _workspace(_definition, _session);
        if (std::wstring_view(args[2]) == L"tree")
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
        const auto _name = _path.ToUtf8();
        std::cerr << _name.View() << ": " << error.what() << '\n';
        return 1;
    }
}
