#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "ComponentCatalog.h"
#include <iomanip>
#include <sstream>
#include "Application/Editor/ComponentSchema.h"
#include <algorithm>
#include <format>
#include "Layout.h"
#include "ShortcutPanel.h"
#include <charconv>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;
    Workspace::Workspace(FlintStd::shared_ptr<const Definition> source, SceneSession& session,
                         FlintStd::shared_ptr<Panels> shared, FlintStd::shared_ptr<const Commands> commands)
        : m_session(&session)
        , m_source(source)
        , catalog(commands ? FlintStd::move(commands) : FlintStd::make_shared<const Commands>(LoadCommands()))
        , panels(shared ? FlintStd::move(shared) : FlintStd::make_shared<Panels>())
        , tree(source)
        , docking(*source, tree)
        , menu(*source, tree, *catalog)
    {
        const auto& _nodes = source->elements;
        for (ui4 i = 0; i < _nodes.size(); ++i)
        {
            const auto& _node = _nodes[i];
            const auto _handle = tree.Handle({ i });
            const auto& _id = source->Get(_node.id);
            if (_id == "toolbar" || _id == "projectTabs" || _id == "toolbarSpace" || _id == "toolbarGap")
            {
                tree.Resolve(_handle)->style.background = tree.StyleOf("menubar").background;
            }
            if (_id == "createScene")
            {
                m_createScene = _handle;
            }
            if (_id == "selection")
            {
                m_selection = _handle;
            }
            if (_id == "component")
            {
                m_component = _handle;
            }
            if (_id == "customRow")
            {
                m_customRow = _handle;
            }
            if (_id == "customValue")
            {
                m_customValue = _handle;
            }
            if (_id == "nextProperty")
            {
                m_nextProperty = _handle;
            }
            if (_id == "historyList")
            {
                history.Bind(_handle);
            }
            if (source->Get(_node.type) != "button")
            {
                continue;
            }

            if (_id == "play")
            {
                m_play = _handle;
            }
            if (_id == "pause")
            {
                m_pause = _handle;
            }
            if (_id == "step")
            {
                m_step = _handle;
            }
            if (_id == "undo")
            {
                m_undo = _handle;
            }
            if (_id == "redo")
            {
                m_redo = _handle;
            }
            if (_id == "reset")
            {
                m_reset = _handle;
            }

            const auto _field = FindTransformField(_id);
            if (_field.group)
            {
                m_fields.push_back({ _handle, _field.group->member, _field.axis, _id.back(), _field.group->step });
            }
        }
        Refresh();
    }

    void Workspace::RefreshPlayback()
    {
        const bool _running = m_playback != PlaybackState::Stopped;
        const bool _paused = m_playback == PlaybackState::Paused;
        if (auto* _play = tree.Resolve(m_play))
        {
            _play->style.enabled = Session().Active() || _running;
            _play->selected = _running;
        }
        if (auto* _pause = tree.Resolve(m_pause))
        {
            _pause->style.enabled = _running;
            _pause->selected = _paused;
        }
        if (auto* _step = tree.Resolve(m_step))
        {
            _step->style.enabled = _paused;
        }
    }

    void Workspace::Playback(PlaybackCommand command)
    {
        switch (command)
        {
        case PlaybackCommand::Play:
        case PlaybackCommand::Resume:
            m_playback = PlaybackState::Playing;
            break;
        case PlaybackCommand::Pause:
            m_playback = PlaybackState::Paused;
            break;
        case PlaybackCommand::Stop:
            m_playback = PlaybackState::Stopped;
            break;
        case PlaybackCommand::Step:
            break;
        }
        RefreshPlayback();
        if (onPlayback)
        {
            onPlayback(command);
        }
    }

    void Workspace::UseSession(SceneSession& scene)
    {
        if (m_session == &scene)
        {
            return;
        }
        EndEdit(false);
        m_session = &scene;
        for (auto& entry : m_copies)
        {
            entry.second->UseSession(scene);
        }
        Refresh();
    }

    void Workspace::StopPlayback()
    {
        if (m_playback != PlaybackState::Stopped)
        {
            Playback(PlaybackCommand::Stop);
        }
        playbackHover = playbackPressed = {};
    }

    ElementHandle Workspace::PlaybackAt(si4 x, si4 y)
    {
        for (auto button : { m_play, m_pause, m_step })
        {
            const auto* _state = tree.Resolve(button);
            if (_state && _state->style.enabled)
            {
                const auto _r = tree.Bounds(button.index);
                if (x >= _r.x && x < _r.x + _r.width && y >= _r.y && y < _r.y + _r.height)
                {
                    return button;
                }
            }
        }
        return {};
    }

    void Workspace::EmitPlayback(DrawCommandBuffer& buffer)
    {
        for (auto button : { m_play, m_pause, m_step })
        {
            const auto* _state = tree.Resolve(button);
            if (!_state)
            {
                continue;
            }
            const auto _r = tree.Bounds(button.index);
            if (_r.width < 14 || _r.height < 12)
            {
                continue;
            }
            const auto& _style = tree.StyleOf(!_state->style.enabled ? "playbackDisabled"
                                              : button == playbackHover && button == playbackPressed ? "playbackPressed"
                                              : button == playbackHover                              ? "playbackHover"
                                              : _state->selected ? "playbackActive"
                                                                 : "playbackButton");
            buffer.Add(_r, _style);
            if (button != m_play)
            {
                buffer.Add({ _r.x, _r.y, 1, _r.height }, tree.StyleOf("menubar"));
            }
            const auto _x = _r.x + _r.width / 2;
            const auto _y = _r.y + _r.height / 2;
            const auto _fill = [&](si4 x, si4 y, si4 w, si4 h)
            { buffer.rectangles.emplace_back(DrawRectangle{ { _x + x, _y + y, w, h }, _style.color }); };
            if (button == m_pause)
            {
                _fill(-4, -5, 3, 10);
                _fill(1, -5, 3, 10);
            }
            else if (button == m_play && _state->selected)
            {
                _fill(-4, -4, 8, 8);
            }
            else
            {
                const bool _step = button == m_step;
                for (si4 i = 0; i < 8; ++i)
                {
                    const auto _half = 5 - (i * 4 + 3) / 7;
                    _fill((_step ? -5 : -3) + i, -_half, 1, _half * 2);
                }
                if (_step)
                {
                    _fill(4, -5, 2, 10);
                }
            }
        }
    }

    void Workspace::SetProject(const Path& path, bool dirty)
    {
        panels->SetProject(path, Session());
        m_dirty = dirty;
    }

    void Workspace::RefreshProperties()
    {
        m_property = nullptr;
        auto* _row = tree.Resolve(m_customRow);
        if (!_row || !Session().HasSelection())
        {
            return;
        }
        const auto& _object = Session().Selected();
        size _count = 0;
        for (const auto& field : Components())
        {
            if (_object.Has(field.initial.type.View()))
            {
                if (!_count || _count == m_propertyIndex)
                {
                    m_property = &field;
                }
                ++_count;
            }
        }
        _row->style.height = Pixels{ _count ? 30 : 0 };
        if (m_propertyIndex >= _count)
        {
            m_propertyIndex = 0;
        }
        if (auto* _next = tree.Resolve(m_nextProperty))
        {
            _next->style.enabled = _count > 1;
        }
        if (auto* _button = tree.Resolve(m_customValue); _button && m_property)
        {
            _button->text = FlintStd::make_shared<const UTF8Text>(FlintStd::format("{} / {}  {}", m_property->initial.type.View(),
                m_property->label.View(), m_property->Read(_object)));
        }
    }

    void Workspace::Refresh()
    {
        RefreshPlayback();
        panels->Refresh(Session());
        const bool _active = Session().Active();
        const auto& _nodes = m_source->elements;
        for (ui4 i = 0; i < _nodes.size(); ++i)
        {
            const auto& _node = _nodes[i];
            const auto& _id = m_source->Get(_node.id);
            auto& _state = *tree.Resolve(tree.Handle({ i }));
            const auto _label = [&](FlintStd::string text)
            { _state.text = FlintStd::make_shared<const UTF8Text>(FlintStd::move(text)); };
            if (_id == "commandInput")
            {
                m_command = tree.Handle({ i });
                if (m_editing == m_command)
                {
                    _state.text = FlintStd::make_shared<const UTF8Text>(UTF8Text("> ") + m_input + UTF8Text("|"));
                }
                else
                {
                    _label("> Type help for commands");
                }
            }
            else if (_id == "sceneTitle")
            {
                _label(_active ? FlintStd::format("Scene    ({})", Session().Objects().size()) : "No scene");
            }
            else if (_id == "shellKind" || _id == "shellStatus" || _id == "projectPath" ||
                     _id == "projectInfo" || _id == "filterLog" || _id == "collapseLog" || _id == "logCount")
            {
                _state.text = FlintStd::make_shared<const UTF8Text>(panels->Label(_id, m_dirty));
            }
            if (_id == "createScene")
            {
                _state.style.height = Pixels{ _active ? 0 : 28 };
            }
            if (_id == "objectTools" || _id == "objectList")
            {
                _state.placement = _active ? FlintStd::optional<Rect>{} : Rect{};
            }
            if (i && m_source->Get(_nodes[_node.parent.value].id) == "inspector" && _id != "selection")
            {
                _state.placement = Session().HasSelection() ? FlintStd::optional<Rect>{} : Rect{};
            }
        }
        RefreshProperties();
        if (!Session().HasSelection())
        {
            if (auto* _label = tree.Resolve(m_selection))
            {
                _label->text = FlintStd::make_shared<const UTF8Text>("No selection");
            }
            return;
        }
        const auto& _selected = Session().Selected();
        if (auto* _label = tree.Resolve(m_selection))
        {
            _label->text = FlintStd::make_shared<const UTF8Text>(_selected.name);
        }
        if (auto* _label = tree.Resolve(m_component))
        {
            FlintStd::string _types(_selected.component.View());
            for (const auto& type : _selected.Additional())
            {
                _types += ", ";
                _types += type.View();
            }
            _label->text = FlintStd::make_shared<const UTF8Text>(FlintStd::move(_types));
        }
        for (const auto& field : m_fields)
        {
            const auto _value = (_selected.transform.*field.group).*field.axis;
            tree.Resolve(field.button)->text =
                FlintStd::make_shared<const UTF8Text>(FlintStd::format("{}  {}", field.name, _value));
        }
        if (Editing() && m_editing != m_command)
        {
            tree.Resolve(m_editing)->text = FlintStd::make_shared<const UTF8Text>(m_input + UTF8Text("|"));
        }
    }

    bool Workspace::BeginEdit(ElementHandle handle)
    {
        if (!tree.Resolve(handle))
        {
            return false;
        }
        if (handle == m_command)
        {
            m_input = {};
            m_recall = 0;
        }
        else if (!Session().HasSelection())
        {
            return false;
        }
        else if (handle == m_customValue && m_property)
        {
            m_input = UTF8Text(FlintStd::format("{}", m_property->Read(Session().Selected())));
        }
        else if (handle == m_selection)
        {
            m_input = Session().Selected().name;
        }
        else
        {
            const auto _it = FlintStd::ranges::find(m_fields, handle, &Field::button);
            if (_it == m_fields.end())
            {
                return false;
            }
            m_input = UTF8Text(FlintStd::format("{}", (Session().Selected().transform.*_it->group).*_it->axis));
        }
        m_editing = handle;
        m_replace = true;
        Refresh();
        return true;
    }

    void Workspace::Input(const UTF8Text& text)
    {
        if (!Editing())
        {
            return;
        }
        const auto _next = m_replace ? text : m_input + text;
        if (_next.View().size() <= 128)
        {
            m_input = _next;
            m_replace = false;
            Refresh();
        }
    }

    void Workspace::Backspace()
    {
        auto _bytes = m_input.View();
        if (!_bytes.empty())
        {
            size _end = _bytes.size() - 1;
            while (_end && (static_cast<ui1>(_bytes.ByteAt(_end)) & 0xc0) == 0x80)
            {
                --_end;
            }
            m_input = m_replace ? UTF8Text{} : UTF8Text(FlintStd::string(_bytes.substr(0, _end)));
            m_replace = false;
            Refresh();
        }
    }

    void Workspace::RecallCommand(bool older)
    {
        if (!Editing() || m_editing != m_command || (older ? m_recall == m_commands.size() : !m_recall))
        {
            return;
        }
        if (!m_recall)
        {
            m_draft = m_input;
        }
        m_recall = older ? m_recall + 1 : m_recall - 1;
        m_input = m_recall ? m_commands[m_recall - 1] : m_draft;
        m_replace = false;
        Refresh();
    }

    void Workspace::RunEdit(FlintStd::string_view line)
    {
        FlintStd::istringstream _input{ FlintStd::NativeString(line) };
        FlintStd::string _id, _arg;
        _input >> _id;
        const auto _entry = catalog->find(_id);
        if (_entry == catalog->end() || !IsEdit(_entry->second))
        {
            panels->Log(UTF8Text("Unknown command. Type help."), true);
            return;
        }
        FlintEngine::List<UTF8Text> _args;
        while (_input >> FlintStd::ws && !_input.eof())
        {
            if (!(_input >> FlintStd::quoted(_arg)))
            {
                panels->Log(UTF8Text("Invalid argument"), true);
                return;
            }
            _args.emplace_back(_arg);
        }
        try
        {
            if (!ApplyEdit(Session(), _entry->second, _args, Components()))
            {
                panels->Log(UTF8Text("Unavailable edit or wrong argument count"), true);
            }
        }
        catch (const FlintStd::invalid_argument& error)
        {
            panels->Log(UTF8Text(error.what()), true);
        }
    }

    void Workspace::SubmitCommand()
    {
        if (!Editing() || m_editing != m_command)
        {
            EndEdit(true);
            return;
        }
        auto _line = m_input.View();
        const auto _start = _line.find_first_not_of(' ');
        if (_start == FlintStd::string_view::npos)
        {
            BeginEdit(m_command);
            return;
        }
        m_commands.push_front(m_input);
        if (m_commands.size() > 64)
        {
            m_commands.pop_back();
        }

        _line = _line.substr(_start, _line.find_last_not_of(' ') - _start + 1);
        if (_line == "clear")
        {
            panels->Action("clearLog", Session());
        }
        else
        {
            panels->ShowAll();
            panels->Log(UTF8Text("> ") + m_input);
            if (_line == "help")
            {
                panels->Log(UTF8Text("help | echo <text> | scene | clear | scene edit IDs"));
            }
            else if (_line.starts_with("echo "))
            {
                panels->Log(UTF8Text(FlintStd::string(_line.substr(5))));
            }
            else if (_line == "scene")
            {
                panels->Log(UTF8Text(FlintStd::format("{} objects", Session().Objects().size())));
            }
            else
            {
                RunEdit(_line);
            }
        }
        BeginEdit(m_command);
    }

    void Workspace::EndEdit(bool commit)
    {
        if (commit && m_editing != m_command && Session().HasSelection())
        {
            if (m_editing == m_selection)
            {
                Session().Rename(m_input);
            }
            else if (m_editing == m_customValue && m_property)
            {
                const auto& _field = m_property->initial;
                const UTF8Text _args[]{ _field.type, _field.key, m_input };
                try
                {
                    if (!ApplyEdit(Session(), Action::SetProperty, _args, Components()))
                    {
                        panels->Log(UTF8Text("Unavailable property"), true);
                    }
                }
                catch (const FlintStd::invalid_argument&)
                {
                    panels->Log(UTF8Text("Invalid property value: ") + m_input, true);
                }
            }
            else if (const auto _it = FlintStd::ranges::find(m_fields, m_editing, &Field::button); _it != m_fields.end())
            {
                auto _value = Session().Selected().transform;
                auto& _axis = (_value.*_it->group).*_it->axis;
                const auto _text = m_input.View();
                sf4 _number{};
                const auto _result = FlintStd::from_chars(_text.data(), _text.data() + _text.size(), _number);
                if (_result.ec != FlintStd::errc{} || _result.ptr != _text.data() + _text.size() ||
                    !FlintStd::isfinite(_number) || FlintStd::abs(_number) > 10000000.f)
                {
                    panels->Log(UTF8Text("Invalid transform value: ") + m_input, true);
                }
                else if (_axis != _number)
                {
                    _axis = _number;
                    Session().Change(_value);
                }
            }
        }
        m_editing = {};
        m_input = {};
        Refresh();
    }

    void Workspace::Undo()
    {
        Session().Undo();
        Refresh();
    }

    void Workspace::Redo()
    {
        Session().Redo();
        Refresh();
    }

    void Workspace::Activate(ElementHandle handle, bool decrease)
    {
        auto* _state = tree.Resolve(handle);
        if (!_state || !_state->style.enabled)
        {
            return;
        }
        if (!decrease && handle == m_play)
        {
            Playback(m_playback == PlaybackState::Stopped ? PlaybackCommand::Play : PlaybackCommand::Stop);
            return;
        }
        if (!decrease && handle == m_pause)
        {
            Playback(m_playback == PlaybackState::Paused ? PlaybackCommand::Resume : PlaybackCommand::Pause);
            return;
        }
        if (!decrease && handle == m_step)
        {
            Playback(PlaybackCommand::Step);
            return;
        }
        if (!decrease && handle == m_command)
        {
            BeginEdit(handle);
            return;
        }
        if (!decrease && panels->Action(m_source->Get(m_source->elements[handle.index.value].id), Session()))
        {
            Refresh();
            return;
        }
        if (!Session().HasSelection())
        {
            if (!decrease && handle != m_createScene)
            {
                docking.Select(handle.index);
            }
            if (!decrease && handle == m_createScene)
            {
                Session() = SceneSession{};
                panels->Log(UTF8Text("Created scene"));
                Refresh();
            }
            return;
        }
        if (handle == m_nextProperty && m_property)
        {
            ++m_propertyIndex;
            Refresh();
            return;
        }
        if (handle == m_customValue && m_property)
        {
            BeginEdit(handle);
            return;
        }
        if (!decrease && handle == m_selection)
        {
            BeginEdit(handle);
            return;
        }
        for (const auto& field : m_fields)
        {
            if (field.button == handle)
            {
                auto _transform = Session().Selected().transform;
                auto& _value = (_transform.*field.group).*field.axis;
                _value = FlintStd::round((_value + (decrease ? -field.step : field.step)) * 10.f) / 10.f;
                _value = FlintStd::clamp(_value, -10000000.f, 10000000.f);
                if (_value == 0)
                {
                    _value = 0;
                }
                Session().Change(_transform);
                Refresh();
                return;
            }
        }
        if (decrease)
        {
            return;
        }
        if (handle == m_undo)
        {
            Execute({ Action::Undo });
            return;
        }
        if (handle == m_redo)
        {
            Execute({ Action::Redo });
            return;
        }
        if (handle == m_reset)
        {
            Execute({ Action::ResetTransform });
            return;
        }
        docking.Select(handle.index);
    }
    void Workspace::Execute(Command command)
    {
        if (IsEdit(command.action))
        {
            ApplyEdit(Session(), command.action);
            Refresh();
            return;
        }
        switch (command.action)
        {
        case Action::ShowPanel:
            if (!docking.Select(command.panel))
            {
                docking.Restore(command.panel);
            }
            break;
        case Action::ResetLayout:
            docking.Reset();
            break;
        default:
            break;
        }
    }

    void Workspace::Arrange(Rect bounds)
    {
        docking.Arrange(tree, bounds);
        const auto _copies = docking.AttachedCopies();
        FlintStd::erase_if(m_copies, [&](const auto& entry)
                      { return FlintStd::find(_copies.begin(), _copies.end(), Index{ entry.first }) == _copies.end(); });
        for (auto panel : _copies)
        {
            const auto _type = docking.TypeOf(panel);
            // NOTE: Reuse the panel definition but keep its UI handles and edit state local to this instance.
            auto& _copy = m_copies[panel.value];
            if (!_copy)
            {
                _copy = FlintStd::make_unique<Workspace>(m_source, Session(), FlintStd::make_shared<Panels>(panels), catalog);
            }
            _copy->m_dirty = m_dirty;
            _copy->Refresh();
            auto& _tree = _copy->tree;
            _tree.Resolve(_tree.Handle(_type))->placement = docking.ContentBounds(tree, panel);
            _tree.Arrange({});
            _copy->history.Arrange(_tree, Session());
        }
        history.Arrange(tree, Session());
        menu.Arrange(tree, bounds, Session().CanUndo(), Session().CanRedo());
    }

    Workspace& Workspace::ContentAt(si4 x, si4 y)
    {
        for (const auto& entry : m_copies)
        {
            const auto _r = docking.ContentBounds(tree, { entry.first });
            if (x >= _r.x && y >= _r.y && x < _r.x + _r.width && y < _r.y + _r.height)
            {
                return *entry.second;
            }
        }
        return *this;
    }

    Workspace& Workspace::EditView()
    {
        for (const auto& entry : m_copies)
        {
            if (entry.second->Editing())
            {
                return *entry.second;
            }
        }
        return *this;
    }

    bool Workspace::Showing(Index type) const
    {
        if (type == Index{})
        {
            return false;
        }
        return tree.Bounds(type).height || FlintStd::ranges::any_of(m_copies, [&](const auto& entry)
                                                               { return entry.second->tree.Bounds(type).height > 0; });
    }

    void Workspace::Emit(DrawCommandBuffer& buffer, ShortcutPanel* shortcuts)
    {
        EmitContent(buffer, shortcuts);
        DrawCommandBuffer _extra;
        for (auto& entry : m_copies)
        {
            if (docking.ContentBounds(tree, { entry.first }).height)
            {
                entry.second->EmitContent(_extra, shortcuts);
                buffer.Append(FlintStd::move(_extra));
            }
        }
        docking.EmitOverlay(buffer, tree);
    }

    void Workspace::EmitContent(DrawCommandBuffer& buffer, ShortcutPanel* shortcuts)
    {
        tree.Emit(buffer);
        EmitPlayback(buffer);
        scrollBars.clear();
        panels->Emit(buffer, tree, Session(), &scrollBars);
        history.Emit(buffer, tree, Session(), &scrollBars);
        if (shortcuts)
        {
            shortcuts->Emit(buffer, tree, &scrollBars);
        }
        docking.Emit(buffer, tree);
    }

    Rect Workspace::ViewportBounds(Index panel, bool game) const
    {
        if (!docking.ContentBounds(tree, panel).height)
        {
            return {};
        }
        const auto _copy = m_copies.find(panel.value);
        const auto& _tree = _copy == m_copies.end() ? tree : _copy->second->tree;
        return _tree.BoundsOf(game ? "gameView" : "grid");
    }
}
