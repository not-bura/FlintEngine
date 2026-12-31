#include "Operations.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Presentation/Editor/ComponentCatalog.h"
#include "Presentation/Editor/Docking.h"
#include "Presentation/Editor/Menu.h"

#include "Domain/Version.h"
#include "SceneReport.h"
#include "Domain/Scene/WorldTransforms.h"

#include "Infrastructure/IO/ProjectFiles.h"
#include "Presentation/Editor/Commands.h"
#include "Infrastructure/IO/TextFile.h"
#include "Presentation/Editor/WorkspaceFile.h"
#include <iostream>

namespace
{
    using namespace FlintEngine;
    void PrintTree(const UI::Definition& source, FlintStd::ostream& output)
    {
        FlintEngine::List<size> _depths;
        _depths.reserve(source.elements.size());
        for (const auto& node : source.elements)
        {
            const auto _depth = node.parent == UI::Index{} ? 0 : _depths.at(node.parent.value) + 1;
            _depths.push_back(_depth);
            output << UTF8String(_depth * 4, ' ') << source.Get(node.type);
            if (node.id.value)
            {
                output << '#' << source.Get(node.id);
            }
            for (ui4 i = 0; i < node.classCount; ++i)
            {
                output << '.' << source.Get(source.classes[node.classStart + i]);
            }
            output << '\n';
        }
    }
}

namespace FlintEngine::Editor
{
    namespace
    {
        SceneSession LoadScene(const Path& path)
        {
            return SceneSession::Restore(IO::ReadText(IO::StartupWorld(path)));
        }

        void PrintSceneSummary(const SceneSession& session, FlintStd::ostream& output)
        {
            output << "{\"version\":\"" << SCENE_REPORT_VERSION.ToString()
                   << "\",\"objects\":" << session.Objects().size() << "}\n";
        }
    }

    void PrintVersions(FlintStd::ostream& output)
    {
        output << "FlintEngine " << ENGINE_VERSION.ToString() << " | FlintScript " << SCRIPT_VERSION.ToString()
               << " | Assembly " << ASSEMBLY_VERSION.ToString() << " | Project " << PROJECT_VERSION.ToString()
               << " | Native ABI " << NATIVE_VERSION.ToString() << " | Scene report " << SCENE_REPORT_VERSION.ToString()
               << " | Shortcuts " << SHORTCUTS_VERSION.ToString() << " | Shortcut user "
               << SHORTCUT_USER_VERSION.ToString() << '\n';
    }

    void PrintCommands(const Commands& commands, FlintStd::ostream& output)
    {
        for (const auto& [id, action] : commands)
        {
            output << id << '\t' << (IsQuery(action) ? "query" : IsEdit(action) ? "edit" : "window") << '\n';
        }
    }

    void PrintQuery(Action action, const Path& path, const Commands& commands, FlintStd::ostream& output)
    {
        if (action == Action::SceneInspect)
        {
            InspectScene(LoadScene(path), output);
            return;
        }
        if (action == Action::SceneCheck)
        {
            const auto _session = LoadScene(path);
            Runtime::WorldTransforms{}.Update(_session.Objects());
            PrintSceneSummary(_session, output);
            return;
        }

        const auto _definition = LoadLayout(path);
        UI::Tree _tree(_definition);
        Docking _docking(*_definition, _tree);
        MenuBar _menu(*_definition, _tree, commands);
        if (action == Action::UITree)
        {
            PrintTree(*_definition, output);
        }
        else
        {
            output << "OK: " << _definition->elements.size() << " elements\n";
        }
    }

    void EditCopy(const Path& input, const Path& destination, const Commands& commands,
                  Span<const UTF8Text> tokens, FlintStd::ostream& output)
    {
        auto _session = LoadScene(input);
        for (size i = 0; i < tokens.size(); ++i)
        {
            const auto _id = tokens[i].View();
            const auto _entry = commands.find(_id);
            if (_entry == commands.end() || !IsEdit(_entry->second))
            {
                throw FlintStd::invalid_argument("Expected scene edit: " + FlintStd::NativeString(_id));
            }
            const auto _arity = ACTIONS[static_cast<size>(_entry->second)].arguments;
            if (_arity > tokens.size() - i - 1)
            {
                throw FlintStd::invalid_argument("Missing arguments for " + FlintStd::NativeString(_id));
            }
            const auto _args = tokens.subspan(i + 1).first(_arity);
            i += _arity;
            if (!ApplyEdit(_session, _entry->second, _args, Components()))
            {
                throw FlintStd::runtime_error("Unavailable edit: " + FlintStd::NativeString(_id));
            }
        }
        Runtime::WorldTransforms{}.Update(_session.Objects());
        if (_session.World() && destination.Native().extension() != L".fworld")
        {
            throw FlintStd::runtime_error("Choose a .fworld output file");
        }
        IO::ProjectFiles{}.Write(destination, _session.Snapshot(), false);
        PrintSceneSummary(_session, output);
    }
}
