#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Layout.h"
#include "WorkspaceFile.h"
#include "ShortcutPanel.h"
#include <stdexcept>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    class MemoryFiles final : public ProjectStorage
    {
    private:
        FlintStd::map<UTF8Text, UTF8Text> m_files;

    public:
        bool readOnly = false;

        UTF8Text Read(const Path& path) override
        {
            return m_files.at(path.ToUTF8());
        }

        bool Exists(const Path& path) override
        {
            return m_files.contains(path.ToUTF8());
        }

        void Write(const Path& path, const UTF8Text& data, bool) override
        {
            if (readOnly)
            {
                throw FlintStd::runtime_error("Read-only");
            }
            m_files.insert_or_assign(path.ToUTF8(), data);
        }

        void Archive(const Path&) override
        {
            throw FlintStd::logic_error("Unexpected archive");
        }

        void Clear(const Path&) override
        {
            throw FlintStd::logic_error("Unexpected removal");
        }
    };
}

int main()
{
    using enum Shortcuts::Layer;
    MemoryFiles _storage;
    const auto _user = Path::FromUTF8(UTF8Text("User.cfg"));
    const auto _editor = Path::FromUTF8(UTF8Text("Editor.cfg"));
    const auto _first = Path::FromUTF8(UTF8Text("シーン.flint"));
    const auto _other = Path::FromUTF8(UTF8Text("Second.flint"));
    const UTF8Text _save("save-project"), _open("open-project");
    Shortcuts _keys(_storage);
    _keys.Initialize(_user, _editor);
    if (_keys.Available(Project) || _keys.ActiveKeys(_save).at(0) != "Ctrl+S")
    {
        return 1;
    }
    _keys.Assign(Editor, _save, UTF8Text("F2"));
    _keys.SetProject(_first);
    _keys.Assign(Project, _save, UTF8Text("F3"));
    _keys.Assign(Personal, _save, UTF8Text("F6"));
    if (_keys.ActiveLayer(_save) != Personal)
    {
        return 2;
    }
    _keys.Toggle(Personal);
    if (_keys.ActiveKeys(_save).at(0) != "F3")
    {
        return 3;
    }
    _keys.Toggle(Personal, _save);
    if (!_keys.Enabled(Personal, _save) || _keys.Enabled(Personal, _open) || _keys.ActiveLayer(_save) != Personal)
    {
        return 21;
    }
    _keys.Toggle(Personal, _save);
    _keys.Toggle(Project, _save);
    if (_keys.ActiveKeys(_save).at(0) != "F2")
    {
        return 4;
    }
    Shortcuts _next(_storage);
    _next.Initialize(_user, _editor);
    _next.SetProject(_first);
    if (_next.Enabled(Personal) || !_next.Ignored(Project, _save) || _next.ActiveKeys(_save).at(0) != "F2")
    {
        return 5;
    }
    _next.Toggle(Project, _save);
    _next.SetProject(_other);
    if (_next.Get(Project, _save) || _next.ActiveKeys(_save).at(0) != "F6")
    {
        return 6;
    }
    _next.SetProject(_first);
    if (_next.ActiveKeys(_save).at(0) != "F3")
    {
        return 7;
    }
    _next.Assign(Project, _open, UTF8Text("F2"));
    _next.Assign(Project, _save, FlintStd::nullopt);
    if (!_next.ActiveKeys(_save).empty() || _next.ActiveKeys(_open).empty())
    {
        return 8;
    }
    try
    {
        _next.Assign(Project, _save, UTF8Text("F2"));
        return 9;
    }
    catch (const FlintStd::runtime_error&)
    {
    }
    SceneSession _session;
    Workspace _view(LoadLayout(DefaultLayout()), _session);
    _view.Arrange({ 0, 0, 1280, 800 });
    if (_view.menu.Lookup(_next, UTF8Text("F2")).action != Action::OpenProject ||
        _view.menu.Lookup(_next, UTF8Text("Ctrl+O")).action != Action::None)
    {
        return 10;
    }
    _next.Assign(Project, _open, UTF8Text{});
    if (!_next.ActiveKeys(_open).empty() || _next.ActiveKeys(_save).empty())
    {
        return 11;
    }
    _next.SetProject({});
    _next.Toggle(Personal);
    _next.Toggle(Editor);
    if (_next.ActiveLayer(_save) != Default)
    {
        return 12;
    }
    const auto _bindings = Path::FromUTF8(UTF8Text("Bindings.cfg"));
    const auto _stateFile = Path::FromUTF8(UTF8Text("Bindings.cfg.state"));
    for (const auto* _invalid : { "FlintShortcuts3", "FlintShortcuts 0.2.0", "FlintShortcuts 0.1.1" })
    {
        _storage.Write(_bindings, UTF8Text(_invalid), true);
        try
        {
            Shortcuts(_storage).Initialize(_bindings, _editor);
            return 33;
        }
        catch (const FlintStd::runtime_error&)
        {
        }
    }
    _storage.Write(_bindings, UTF8Text("FlintShortcuts 0.1.0\nbind save-project Ctrl+S\n"), true);
    _storage.Write(_stateFile, UTF8Text("FlintShortcutUser 0.1.1"), true);
    try
    {
        Shortcuts(_storage).Initialize(_bindings, _editor);
        return 34;
    }
    catch (const FlintStd::runtime_error&)
    {
    }
    _storage.Write(_stateFile, UTF8Text("FlintShortcutUser 0.1.0\n"), true);
    Shortcuts _multi(_storage);
    _multi.Initialize(_bindings, _editor);
    const UTF8Text _triple("Ctrl+Alt+Shift+K"), _original("Ctrl+S");
    _multi.EditKey(Personal, _save, 1, _triple);
    const auto _delta = _storage.Read(_bindings);
    if (!_delta.View().starts_with("FlintShortcuts 0.1.0\n") || _delta.View().find("Ctrl+S") != FlintStd::string_view::npos ||
        _delta.View().find("add save-project Ctrl+Alt+Shift+K") == FlintStd::string_view::npos)
    {
        return 28;
    }
    if (_multi.ActiveKeys(_save).size() != 2 || _view.menu.Lookup(_multi, _triple).action != Action::SaveProject ||
        _view.menu.Lookup(_multi, _original).action != Action::SaveProject)
    {
        return 15;
    }
    _multi.ToggleKey(Personal, _save, _original);
    Shortcuts _restored(_storage);
    _restored.Initialize(_bindings, _editor);
    if (_restored.ActiveKeys(_save) != Shortcuts::Keys{ _triple } ||
        _view.menu.Lookup(_restored, _original).action != Action::None)
    {
        return 16;
    }
    _restored.ToggleKey(Personal, _save, _original);
    _restored.EditKey(Personal, _save, 1, FlintStd::nullopt);
    if (_restored.ActiveKeys(_save) != Shortcuts::Keys{ _original })
    {
        return 17;
    }
    _restored.EditKey(Editor, _open, 0, _original);
    _restored.EditKey(Editor, _open, 1, _triple);
    if (_restored.ActiveKeys(_open) != Shortcuts::Keys{ _triple })
    {
        return 18;
    }
    const auto _source = LoadLayout(DefaultLayout());
    Workspace _floating(_source, _session);
    ShortcutPanel _panel(_restored);
    _panel.Refresh(_floating.menu, *_source);
    _floating.docking.Isolate(_panel.Panel());
    _floating.Arrange({ 0, 0, 1000, 680 });
    const auto _bounds = _panel.Bounds(_floating.tree);
    auto& _tree = _floating.tree;
    for (ui4 i = 0; i < _source->elements.size(); ++i)
    {
        const auto _id = _source->Get(_source->elements[i].id);
        if (_id == "shortcutHeader" || _id == "shortcutRow")
        {
            _tree.Resolve(_tree.Handle({ i }))->style.height = UI::Pixels{ _id == "shortcutHeader" ? 48 : 32 };
        }
    }
    _floating.Arrange({ 0, 0, 1000, 680 });
    const auto _top = _bounds.y + 48 + 10;
    if (_tree.BoundsOf("shortcutRows").y != _bounds.y + 48 || _tree.BoundsOf("shortcutRow").height)
    {
        return 32;
    }
    for (const auto* chord : { "Ctrl+N", "Ctrl+Alt+Shift+N" })
    {
        if (!_panel.Press(_floating.tree, 360, _top, false) || !_panel.Recording())
        {
            return 19;
        }
        _panel.Record(UTF8Text(chord), false, false);
    }
    _panel.Press(_floating.tree, 220, _top + 32, false);
    if (_restored.ActiveKeys(UTF8Text("new-project")) != Shortcuts::Keys{ UTF8Text("Ctrl+N") })
    {
        return 20;
    }
    _panel.Press(_floating.tree, 180, _top, false);
    if (_restored.Enabled(Personal, UTF8Text("new-project")) || !_restored.Enabled(Personal, _save))
    {
        return 22;
    }
    const UTF8Text _undo("undo"), _redo("redo"), _back("MouseBack"), _forward("MouseForward");
    _session.Change({});
    _view.Arrange({ 0, 0, 1280, 800 });
    if (_view.menu.Lookup(_restored, _back).action != Action::Undo ||
        _view.menu.Lookup(_restored, UTF8Text("Ctrl+Z")).action != Action::Undo)
    {
        return 23;
    }
    _view.Execute(_view.menu.Lookup(_restored, _back));
    _view.Arrange({ 0, 0, 1280, 800 });
    if (_view.menu.Lookup(_restored, _forward).action != Action::Redo ||
        _view.menu.Lookup(_restored, UTF8Text("Ctrl+Y")).action != Action::Redo)
    {
        return 24;
    }
    const auto _shared = Path::FromUTF8(_first.ToUTF8() + UTF8Text(".shortcuts"));
    const auto _before = _storage.Read(_shared);
    const auto _personalBefore = _storage.Read(_bindings);
    _restored.SetProject(_first);
    _panel.Refresh(_floating.menu, *_source);
    auto _undoY = _top;
    for (const auto& entry : _floating.menu.Entries(*_source))
    {
        if (entry.id == _undo)
        {
            break;
        }
        size _rows = 1;
        for (auto layer : Shortcuts::Layers)
        {
            if (const auto* _keys = _restored.Get(layer, entry.id); _keys && _keys->size() > _rows)
            {
                _rows = _keys->size();
            }
        }
        _undoY += static_cast<si4>(_rows) * 32;
    }
    _panel.Press(_floating.tree, 850, _undoY, false);
    _restored.SetProject(_other);
    _restored.SetProject(_first);
    if (_restored.ActiveKeys(_undo) != Shortcuts::Keys{ _back })
    {
        return 30;
    }
    _panel.Press(_floating.tree, 920, _undoY + 32, false);
    if (!_restored.ActiveKeys(_undo).empty() || !_restored.Enabled(Default, _undo))
    {
        return 31;
    }
    _panel.Press(_floating.tree, 850, _undoY, false);
    _restored.Toggle(Editor, _open);
    if (_storage.Read(_shared) != _before || _storage.Read(_bindings) != _personalBefore ||
        _restored.ActiveKeys(_undo) != Shortcuts::Keys{ UTF8Text("Ctrl+Z") })
    {
        return 25;
    }
    _restored.SetProject(_other);
    if (!_restored.Enabled(Editor, _open) || _restored.Muted(Default, _undo, _back))
    {
        return 26;
    }
    _restored.SetProject(_first);
    if (_restored.Enabled(Editor, _open) || !_restored.Muted(Default, _undo, _back))
    {
        return 27;
    }
    Shortcuts _anotherUser(_storage);
    _anotherUser.Initialize(Path::FromUTF8(UTF8Text("Another.cfg")), _editor);
    _anotherUser.SetProject(_first);
    if (!_anotherUser.Enabled(Editor, _open) || _anotherUser.Muted(Default, _undo, _back))
    {
        return 29;
    }
    _storage.readOnly = true;
    try
    {
        _next.Toggle(Default);
        return 13;
    }
    catch (const FlintStd::runtime_error&)
    {
    }
    return _next.Enabled(Default) ? 0 : 14;
}
