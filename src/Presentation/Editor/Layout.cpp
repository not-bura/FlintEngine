#include <algorithm>
#include <format>
#include "Layout.h"
#include "ShortcutPanel.h"
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <unordered_set>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        template <typename T> T Number(std::string_view text, int base = 10)
        {
            T _number{};
            const auto _end = text.data() + text.size();
            std::from_chars_result _result;
            if constexpr (std::is_integral_v<T>)
            {
                _result = std::from_chars(text.data(), _end, _number, base);
            }
            else
            {
                _result = std::from_chars(text.data(), _end, _number);
            }
            if (_result.ec != std::errc{} || _result.ptr != _end || !std::isfinite(_number))
            {
                throw std::runtime_error("Invalid number");
            }
            return _number;
        }

        std::string Quoted(std::string_view text)
        {
            if (text.size() < 2 || text.front() != '"' || text.find('"', 1) != text.size() - 1)
            {
                throw std::runtime_error("Expected quoted text");
            }
            return std::string(text.substr(1, text.size() - 2));
        }

        Value ReadValue(Definition& def, std::string_view name, std::string_view text)
        {
            if (name == "width" || name == "height")
            {
                if (text.ends_with("px"))
                {
                    const auto _px = Number<si4>(text.substr(0, text.size() - 2));
                    if (_px >= 0)
                    {
                        return Pixels{ _px };
                    }
                }
                if (text.ends_with('%'))
                {
                    const auto _percent = Number<sf4>(text.substr(0, text.size() - 1));
                    if (_percent >= 0 && _percent <= 100)
                    {
                        return Percent{ _percent };
                    }
                }
                throw std::runtime_error("Expected pixels or percentage");
            }
            if (name == "color" || name == "background")
            {
                if (text.size() != 7 || !text.starts_with('#'))
                {
                    throw std::runtime_error("Expected #RRGGBB");
                }
                const auto _rgb = Number<ui4>(text.substr(1), 16);
                return Color32{ static_cast<ui1>(_rgb >> 16), static_cast<ui1>(_rgb >> 8), static_cast<ui1>(_rgb),
                                255 };
            }
            if (text == "true" || text == "false")
            {
                return text == "true";
            }
            if (name == "enabled")
            {
                throw std::runtime_error("Expected boolean");
            }
            if (text.starts_with('"'))
            {
                return def.AddString(Quoted(text));
            }
            if (text.find('.') != text.npos)
            {
                return Number<sf4>(text);
            }
            return Number<si4>(text);
        }

        std::string_view Name(std::string_view& text)
        {
            const auto _end =
                text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
            const auto _name = text.substr(0, _end);
            if (_name.empty())
            {
                throw std::runtime_error("Expected name");
            }
            text.remove_prefix(_name.size());
            return _name;
        }

        void Space(std::string_view& text)
        {
            const auto _start = text.find_first_not_of(' ');
            if (!_start || _start == text.npos)
            {
                throw std::runtime_error("Expected space and value");
            }
            text.remove_prefix(_start);
        }
    }

    std::shared_ptr<const Definition> Parse(std::string_view source)
    {
        auto _def = std::make_shared<Definition>();
        std::vector<Index> _path;
        std::unordered_set<std::string_view> _ids;
        ui4 _line = 0;
        if (source.starts_with("\xef\xbb\xbf"))
        {
            source.remove_prefix(3);
        }
        try
        {
            while (!source.empty())
            {
                ++_line;
                auto _text = source.substr(0, source.find('\n'));
                source.remove_prefix(_text.size() + (_text.size() < source.size()));
                _text = _text.substr(0, _text.find_last_not_of(" \r") + 1);
                if (_text.empty())
                {
                    continue;
                }
                const auto _indent = _text.find_first_not_of(' ');
                const auto _depth = _indent / 4;
                if (_indent % 4 || _depth > _path.size() || (!_depth && !_path.empty()))
                {
                    throw std::runtime_error("Expected one root and four-space indentation");
                }
                _text.remove_prefix(_indent);
                if (_text.starts_with('@'))
                {
                    if (!_depth || _depth != _path.size())
                    {
                        throw std::runtime_error("Properties must precede children");
                    }
                    _text.remove_prefix(1);
                    Space(_text);
                    const auto _name = Name(_text);
                    Space(_text);
                    _def->properties.push_back({ _def->AddString(std::string(_name)), ReadValue(*_def, _name, _text) });
                    ++_def->elements.back().propertyCount;
                    continue;
                }

                _path.resize(_depth);
                Element _node;
                if (_depth)
                {
                    _node.parent = _path.back();
                }
                _node.type = _def->AddString(std::string(Name(_text)));
                if (_text.starts_with('#'))
                {
                    _text.remove_prefix(1);
                    const auto _id = Name(_text);
                    if (!_ids.insert(_id).second)
                    {
                        throw std::runtime_error("Duplicate ID");
                    }
                    _node.id = _def->AddString(std::string(_id));
                }
                _node.classStart = static_cast<ui4>(_def->classes.size());
                while (_text.starts_with('.'))
                {
                    _text.remove_prefix(1);
                    _def->classes.push_back(_def->AddString(std::string(Name(_text))));
                    ++_node.classCount;
                }
                if (!_text.empty())
                {
                    Space(_text);
                    _node.text = _def->AddString(Quoted(_text));
                }
                _node.propertyStart = static_cast<ui4>(_def->properties.size());
                _path.push_back({ static_cast<ui4>(_def->elements.size()) });
                _def->elements.push_back(_node);
            }
            if (_path.empty())
            {
                throw std::runtime_error("Missing root");
            }
            return _def;
        }
        catch (const std::runtime_error& error)
        {
            throw std::runtime_error("Line " + std::to_string(_line) + ": " + error.what());
        }
    }

    Workspace::Workspace(std::shared_ptr<const Definition> source, SceneSession& session,
                         std::shared_ptr<Panels> shared)
        : m_session(&session)
        , m_source(source)
        , panels(shared ? std::move(shared) : std::make_shared<Panels>())
        , tree(source)
        , docking(*source, tree)
        , menu(*source, tree)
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

            const auto _bind = [&](std::string_view prefix, Vector3 Transform::* group, sf4 step)
            {
                if (_id.size() != prefix.size() + 1 || !_id.starts_with(prefix))
                {
                    return;
                }
                const auto _axis = std::string_view("XYZ").find(_id.back());
                if (_axis != std::string_view::npos)
                {
                    constexpr std::array _axes{ &Vector3::X, &Vector3::Y, &Vector3::Z };
                    m_fields.push_back({ _handle, group, _axes[_axis], _id.back(), step });
                }
            };
            _bind("position", &Transform::position, 0.5f);
            _bind("rotation", &Transform::rotation, 5.f);
            _bind("scale", &Transform::scale, 0.1f);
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
            { buffer.commands.emplace_back(DrawRectangle{ { _x + x, _y + y, w, h }, _style.color }); };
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
            const auto _label = [&](std::string text)
            { _state.text = std::make_shared<const UTF8Text>(std::move(text)); };
            if (_id == "commandInput")
            {
                m_command = tree.Handle({ i });
                if (m_editing == m_command)
                {
                    _state.text = std::make_shared<const UTF8Text>(UTF8Text("> ") + m_input + UTF8Text("|"));
                }
                else
                {
                    _label("> Type help for commands");
                }
            }
            else if (_id == "sceneTitle")
            {
                _label(_active ? std::format("Scene    ({})", Session().Objects().size()) : "No scene");
            }
            else if (_id == "shellKind" || _id == "shellStatus" || _id == "projectPath" ||
                     _id == "projectInfo" || _id == "filterLog" || _id == "collapseLog" || _id == "logCount")
            {
                _state.text = std::make_shared<const UTF8Text>(panels->Label(_id, m_dirty));
            }
            if (_id == "createScene")
            {
                _state.style.height = Pixels{ _active ? 0 : 28 };
            }
            if (_id == "objectTools" || _id == "objectList")
            {
                _state.placement = _active ? std::optional<Rect>{} : Rect{};
            }
            if (i && m_source->Get(_nodes[_node.parent.value].id) == "inspector" && _id != "selection")
            {
                _state.placement = Session().HasSelection() ? std::optional<Rect>{} : Rect{};
            }
        }
        if (!Session().HasSelection())
        {
            if (auto* _label = tree.Resolve(m_selection))
            {
                _label->text = std::make_shared<const UTF8Text>("No selection");
            }
            return;
        }
        const auto& _selected = Session().Selected();
        if (auto* _label = tree.Resolve(m_selection))
        {
            _label->text = std::make_shared<const UTF8Text>(_selected.name);
        }
        if (auto* _label = tree.Resolve(m_component))
        {
            _label->text = std::make_shared<const UTF8Text>(_selected.component);
        }
        for (const auto& field : m_fields)
        {
            const auto _value = (_selected.transform.*field.group).*field.axis;
            tree.Resolve(field.button)->text =
                std::make_shared<const UTF8Text>(std::format("{}  {}", field.name, _value));
        }
        if (Editing() && m_editing != m_command)
        {
            tree.Resolve(m_editing)->text = std::make_shared<const UTF8Text>(m_input + UTF8Text("|"));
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
        else if (handle == m_selection)
        {
            m_input = Session().Selected().name;
        }
        else
        {
            const auto _it = std::ranges::find(m_fields, handle, &Field::button);
            if (_it == m_fields.end())
            {
                return false;
            }
            m_input = UTF8Text(std::format("{}", (Session().Selected().transform.*_it->group).*_it->axis));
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
            while (_end && (static_cast<ui1>(_bytes[_end]) & 0xc0) == 0x80)
            {
                --_end;
            }
            m_input = m_replace ? UTF8Text{} : UTF8Text(std::string(_bytes.substr(0, _end)));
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

    void Workspace::SubmitCommand()
    {
        if (!Editing() || m_editing != m_command)
        {
            EndEdit(true);
            return;
        }
        auto _line = m_input.View();
        const auto _start = _line.find_first_not_of(' ');
        if (_start == std::string_view::npos)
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
                panels->Log(UTF8Text("help | echo <text> | scene | clear"));
            }
            else if (_line.starts_with("echo "))
            {
                panels->Log(UTF8Text(std::string(_line.substr(5))));
            }
            else if (_line == "scene")
            {
                panels->Log(UTF8Text(std::format("{} objects", Session().Objects().size())));
            }
            else
            {
                panels->Log(UTF8Text("Unknown command. Type help."), true);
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
            else if (const auto _it = std::ranges::find(m_fields, m_editing, &Field::button); _it != m_fields.end())
            {
                auto _value = Session().Selected().transform;
                auto& _axis = (_value.*_it->group).*_it->axis;
                const auto _text = m_input.View();
                sf4 _number{};
                const auto _result = std::from_chars(_text.data(), _text.data() + _text.size(), _number);
                if (_result.ec != std::errc{} || _result.ptr != _text.data() + _text.size() ||
                    !std::isfinite(_number) || std::abs(_number) > 10000000.f)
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
                _value = std::round((_value + (decrease ? -field.step : field.step)) * 10.f) / 10.f;
                _value = std::clamp(_value, -10000000.f, 10000000.f);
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
        switch (command.action)
        {
        case Action::Undo:
            Undo();
            break;
        case Action::Redo:
            Redo();
            break;
        case Action::ResetTransform:
            if (Session().HasSelection())
            {
                Session().Change({}, SceneSession::Operation::ResetTransform);
            }
            Refresh();
            break;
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
        const auto _panels = docking.Panels();
        std::erase_if(m_copies, [&](const auto& entry)
                      { return std::find(_panels.begin(), _panels.end(), Index{ entry.first }) == _panels.end(); });
        for (auto panel : _panels)
        {
            const auto _type = docking.TypeOf(panel);
            if (_type == panel)
            {
                continue;
            }
            // NOTE: Reuse the panel definition but keep its UI handles and edit state local to this instance.
            auto& _copy = m_copies[panel.value];
            if (!_copy)
            {
                _copy = std::make_unique<Workspace>(m_source, Session(), std::make_shared<Panels>(panels));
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
        return tree.Bounds(type).height || std::ranges::any_of(m_copies, [&](const auto& entry)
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
                buffer.commands.insert(buffer.commands.end(), std::make_move_iterator(_extra.commands.begin()),
                                       std::make_move_iterator(_extra.commands.end()));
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
