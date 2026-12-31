#include "Tools.h"
#include "Domain/Std/Streams.h"
#include "Infrastructure/IO/TextFile.h"
#include "Presentation/Editor/WorkspaceFile.h"
#include "Presentation/Shared/Operations.h"
#include <algorithm>
#include <vector>
#include <windows.h>

namespace FlintEngine
{
    namespace
    {
        namespace fs = std::filesystem;
        using namespace Editor;
        using MCP::Arguments;

        UTF8Text Text(const std::string& value)
        {
            return UTF8Text(FlintStd::FromNativeString(value));
        }

        bool Inside(const fs::path& root, const fs::path& path)
        {
            const auto _local = path.lexically_relative(root);
            return !_local.empty() && *_local.begin() != L"..";
        }

        bool Scene(const fs::path& path)
        {
            return path.extension() == L".flint" || path.extension() == L".fworld";
        }

        Path File(const fs::path& root, const std::string& value, bool layout = false, bool output = false)
        {
            const auto _path = Path::FromUTF8(Text(value));
            const auto& _local = _path.Native();
            if (_local.has_root_path() || _local.native().find(L':') != std::wstring::npos ||
                std::find(_local.begin(), _local.end(), L"..") != _local.end() ||
                (layout ? _local.extension() != L".fview" : !Scene(_local)))
            {
                throw std::invalid_argument("Expected a workspace-relative path with the correct extension");
            }
            const auto _full = root / _local;
            const auto _resolved =
                output ? fs::canonical(_full.parent_path()) / _full.filename() : fs::canonical(_full);
            if (!Inside(root, _resolved))
            {
                throw std::invalid_argument("Outside workspace");
            }
            if (output && fs::exists(_resolved))
            {
                throw std::invalid_argument("Choose an unused output filename");
            }
            const auto _file = Path::FromNative(_resolved);
            if (layout || output)
            {
                return _file;
            }
            const auto _world = IO::StartupWorld(_file);
            if (!Inside(root, fs::canonical(_world.Native())))
            {
                throw std::invalid_argument("Startup world outside workspace");
            }
            return _world;
        }

        std::string Projects(const fs::path& root)
        {
            std::vector<std::string> _paths;
            const auto _projects = root / "projects";
            if (fs::is_directory(_projects) && !(GetFileAttributesW(_projects.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                for (fs::recursive_directory_iterator it(_projects), end; it != end; ++it)
                {
                    if (GetFileAttributesW(it->path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
                    {
                        it.disable_recursion_pending();
                        continue;
                    }
                    if (it->is_regular_file() && Scene(it->path()))
                    {
                        const auto _name = Path::FromNative(it->path().lexically_relative(root)).GenericUTF8();
                        _paths.push_back(FlintStd::NativeString(_name.View()));
                    }
                }
            }
            std::sort(_paths.begin(), _paths.end());
            std::string _result;
            for (const auto& path : _paths)
            {
                _result += path + "\n";
            }
            return _paths.empty() ? "No projects" : _result;
        }
    }

    void RegisterTools(MCP::Server& server, const std::filesystem::path& root)
    {
        using namespace Editor;
        using MCP::Field;
        const Field _scene{ "path", "Workspace-relative .flint project or .fworld scene" };
        const Field _layout{ "path", "Optional workspace-relative .fview layout", Field::Type::Text, false };
        server.Register("list_projects", "List projects and worlds under projects/", {},
                        [root](const Arguments&) { return Projects(root); });
        server.Register("version", "Show engine and format versions", {},
                        [](const Arguments&)
                        {
                            FlintStd::ostringstream _out;
                            PrintVersions(_out);
                            return _out.str();
                        });
        server.Register("commands", "List command IDs and kinds. Only edit IDs are valid in scene_edit.", {},
                        [](const Arguments&)
                        {
                            FlintStd::ostringstream _out;
                            PrintCommands(LoadCommands(), _out);
                            return _out.str();
                        });
        const auto _query = [root](Action action)
        {
            return [root, action](const Arguments& args)
            {
                const bool _ui = action == Action::UICheck || action == Action::UITree;
                const auto _path = args.contains("path") ? File(root, args.at("path").front(), _ui) : DefaultLayout();
                FlintStd::ostringstream _out;
                PrintQuery(action, _path, LoadCommands(), _out);
                return _out.str();
            };
        };
        server.Register("scene_check", "Validate a scene and count objects", { _scene }, _query(Action::SceneCheck));
        server.Register("scene_inspect", "Read entities, components, properties and transforms", { _scene },
                        _query(Action::SceneInspect));
        server.Register("ui_check", "Validate layout, menus and docking", { _layout }, _query(Action::UICheck));
        server.Register("ui_tree", "Print the UI element hierarchy", { _layout }, _query(Action::UITree));
        server.Register(
            "scene_edit", "Apply edits in order and save a new copy. Never overwrites a file.",
            { _scene,
              { "output", "Unused relative file in an existing directory. Use .fworld for worlds." },
              { "edits", R"(Edit tokens, e.g. ["select","cube","position","1","0","5"]. See commands for edit IDs.)",
                Field::Type::TextList } },
            [root](const Arguments& args)
            {
                const auto _input = File(root, args.at("path").front());
                const auto _output = File(root, args.at("output").front(), false, true);
                List<UTF8Text> _tokens;
                for (const auto& token : args.at("edits"))
                {
                    _tokens.push_back(Text(token));
                }
                FlintStd::ostringstream _out;
                EditCopy(_input, _output, LoadCommands(), _tokens, _out);
                return _out.str();
            },
            false);
    }
}
