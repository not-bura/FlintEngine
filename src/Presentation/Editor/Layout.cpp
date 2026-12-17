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
        : m_session(session)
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
            if (source->Get(_node.type) == "viewport")
            {
                grid = _handle;
            }
            if (source->Get(_node.type) != "button")
            {
                continue;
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

    void Workspace::SetProject(const Path& path, bool dirty)
    {
        panels->SetProject(path, m_session);
        m_projectPath = path;
        m_dirty = dirty;
    }

    void Workspace::Refresh()
    {
        panels->Refresh(m_session);
        const bool _active = m_session.Active();
        const bool _empty = m_projectPath.Empty();
        const auto _stem = m_projectPath.Stem();
        const std::string _name(_stem.View());
        const auto& _nodes = m_source->elements;
        for (ui4 i = 0; i < _nodes.size(); ++i)
        {
            const auto& _node = _nodes[i];
            const auto& _id = m_source->Get(_node.id);
            auto& _state = *tree.Resolve(tree.Handle({ i }));
            const auto _label = [&](std::string text)
            { _state.text = std::make_shared<const Utf8Text>(std::move(text)); };
            if (_id == "projectTitle")
            {
                const std::string _title = _empty ? (_active ? "Untitled" : "Empty") : _name;
                _label("FLINT   /   " + _title + (m_dirty ? "  *" : ""));
            }
            else if (_id == "sceneTitle")
            {
                _label(_active ? std::format("Scene    ({})", m_session.Objects().size()) : "No scene");
            }
            else if (_id == "projectPath" || _id == "projectInfo" || _id == "filterLog" || _id == "logCount")
            {
                _state.text = std::make_shared<const Utf8Text>(panels->Label(_id, m_dirty));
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
                _state.placement = m_session.HasSelection() ? std::optional<Rect>{} : Rect{};
            }
        }
        if (!m_session.HasSelection())
        {
            if (auto* _label = tree.Resolve(m_selection))
            {
                _label->text = std::make_shared<const Utf8Text>("No selection");
            }
            return;
        }
        const auto& _selected = m_session.Selected();
        if (auto* _label = tree.Resolve(m_selection))
        {
            _label->text = std::make_shared<const Utf8Text>(_selected.name);
        }
        if (auto* _label = tree.Resolve(m_component))
        {
            _label->text = std::make_shared<const Utf8Text>(_selected.component);
        }
        for (const auto& field : m_fields)
        {
            const auto _value = (_selected.transform.*field.group).*field.axis;
            tree.Resolve(field.button)->text =
                std::make_shared<const Utf8Text>(std::format("{}  {}", field.name, _value));
        }
        if (Editing())
        {
            tree.Resolve(m_editing)->text = std::make_shared<const Utf8Text>(m_input + Utf8Text("|"));
        }
    }

    bool Workspace::BeginEdit(ElementHandle handle)
    {
        if (!m_session.HasSelection() || !tree.Resolve(handle))
        {
            return false;
        }
        if (handle == m_selection)
        {
            m_input = m_session.Selected().name;
        }
        else
        {
            const auto _it = std::ranges::find(m_fields, handle, &Field::button);
            if (_it == m_fields.end())
            {
                return false;
            }
            m_input = Utf8Text(std::format("{}", (m_session.Selected().transform.*_it->group).*_it->axis));
        }
        m_editing = handle;
        m_replace = true;
        Refresh();
        return true;
    }

    void Workspace::Input(const Utf8Text& text)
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
            m_input = m_replace ? Utf8Text{} : Utf8Text(std::string(_bytes.substr(0, _end)));
            m_replace = false;
            Refresh();
        }
    }

    void Workspace::EndEdit(bool commit)
    {
        if (commit && m_session.HasSelection())
        {
            if (m_editing == m_selection)
            {
                m_session.Rename(m_input);
            }
            else if (const auto _it = std::ranges::find(m_fields, m_editing, &Field::button); _it != m_fields.end())
            {
                auto _value = m_session.Selected().transform;
                auto& _axis = (_value.*_it->group).*_it->axis;
                const auto _text = m_input.View();
                sf4 _number{};
                const auto _result = std::from_chars(_text.data(), _text.data() + _text.size(), _number);
                if (_result.ec != std::errc{} || _result.ptr != _text.data() + _text.size() ||
                    !std::isfinite(_number) || std::abs(_number) > 10000000.f)
                {
                    panels->Log(Utf8Text("Invalid transform value: ") + m_input, true);
                }
                else if (_axis != _number)
                {
                    _axis = _number;
                    m_session.Change(_value);
                }
            }
        }
        m_editing = {};
        m_input = {};
        Refresh();
    }

    void Workspace::Undo()
    {
        m_session.Undo();
        Refresh();
    }

    void Workspace::Redo()
    {
        m_session.Redo();
        Refresh();
    }

    void Workspace::Activate(ElementHandle handle, bool decrease)
    {
        auto* _state = tree.Resolve(handle);
        if (!_state || !_state->style.enabled)
        {
            return;
        }
        if (!decrease && panels->Action(m_source->Get(m_source->elements[handle.index.value].id), m_session))
        {
            Refresh();
            return;
        }
        if (!m_session.HasSelection())
        {
            if (!decrease && handle != m_createScene)
            {
                docking.Select(handle.index);
            }
            if (!decrease && handle == m_createScene)
            {
                m_session = SceneSession{};
                panels->Log(Utf8Text("Created scene"));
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
                auto _transform = m_session.Selected().transform;
                auto& _value = (_transform.*field.group).*field.axis;
                _value = std::round((_value + (decrease ? -field.step : field.step)) * 10.f) / 10.f;
                _value = std::clamp(_value, -10000000.f, 10000000.f);
                if (_value == 0)
                {
                    _value = 0;
                }
                m_session.Change(_transform);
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
            if (m_session.HasSelection())
            {
                m_session.Change({}, SceneSession::Operation::ResetTransform);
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
        history.Arrange(tree, m_session);
        menu.Arrange(tree, bounds, m_session.CanUndo(), m_session.CanRedo());
    }

    void Workspace::Emit(DrawCommandBuffer& buffer, ShortcutPanel* shortcuts)
    {
        tree.Emit(buffer);
        panels->Emit(buffer, tree, m_session);
        history.Emit(buffer, tree, m_session);
        if (shortcuts)
        {
            shortcuts->Emit(buffer, tree);
        }
        docking.Emit(buffer, tree);
        if (tree.Resolve(grid))
        {
            const auto _b = tree.Bounds(grid.index);
            const FlintEngine::Color32 _line{ 38, 44, 54, 255 };
            for (si4 x = _b.width / 2 % 32; x < _b.width; x += 32)
            {
                buffer.commands.emplace_back(DrawRectangle{ { _b.x + x, _b.y, 1, _b.height }, _line });
            }
            for (si4 y = _b.height / 2 % 32; y < _b.height; y += 32)
            {
                buffer.commands.emplace_back(DrawRectangle{ { _b.x, _b.y + y, _b.width, 1 }, _line });
            }
            if (!m_session.HasSelection())
            {
                return;
            }
            const auto& _position = m_session.Selected().transform.position;
            const auto _x = _b.width / 2 + static_cast<si4>(std::round(_position.X * 32));
            const auto _y = _b.height / 2 - static_cast<si4>(std::round(_position.Y * 32));
            if (_x >= 8 && _x + 8 < _b.width && _y >= 8 && _y + 8 < _b.height)
            {
                const Color32 _accent{ 106, 224, 219, 255 };
                buffer.commands.emplace_back(DrawRectangle{ { _b.x + _x - 8, _b.y + _y - 1, 17, 3 }, _accent });
                buffer.commands.emplace_back(DrawRectangle{ { _b.x + _x - 1, _b.y + _y - 8, 3, 17 }, _accent });
            }
        }
    }
}
