#include <algorithm>
#include <format>
#include "Layout.h"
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
                    _def->m_properties.push_back(
                        { _def->AddString(std::string(_name)), ReadValue(*_def, _name, _text) });
                    ++_def->m_elements.back().m_propertyCount;
                    continue;
                }

                _path.resize(_depth);
                Element _node;
                if (_depth)
                {
                    _node.m_parent = _path.back();
                }
                _node.m_type = _def->AddString(std::string(Name(_text)));
                if (_text.starts_with('#'))
                {
                    _text.remove_prefix(1);
                    const auto _id = Name(_text);
                    if (!_ids.insert(_id).second)
                    {
                        throw std::runtime_error("Duplicate ID");
                    }
                    _node.m_id = _def->AddString(std::string(_id));
                }
                _node.m_classStart = static_cast<ui4>(_def->m_classes.size());
                while (_text.starts_with('.'))
                {
                    _text.remove_prefix(1);
                    _def->m_classes.push_back(_def->AddString(std::string(Name(_text))));
                    ++_node.m_classCount;
                }
                if (!_text.empty())
                {
                    Space(_text);
                    _node.m_text = _def->AddString(Quoted(_text));
                }
                _node.m_propertyStart = static_cast<ui4>(_def->m_properties.size());
                _path.push_back({ static_cast<ui4>(_def->m_elements.size()) });
                _def->m_elements.push_back(_node);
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

    Workspace::Workspace(std::shared_ptr<const Definition> source, SceneSession& session)
        : m_session(session)
        , m_tree(source)
        , m_docking(*source, m_tree)
        , m_menu(*source, m_tree)
    {
        const auto& _nodes = source->m_elements;
        for (ui4 i = 0; i < _nodes.size(); ++i)
        {
            const auto& _node = _nodes[i];
            const auto _handle = m_tree.Handle({ i });
            const auto& _id = source->Get(_node.m_id);
            if (_id == "selection")
            {
                m_selection = _handle;
            }
            if (_id == "component")
            {
                m_component = _handle;
            }
            if (_id == "reload")
            {
                m_reload = _handle;
            }
            if (source->Get(_node.m_type) == "viewport")
            {
                m_grid = _handle;
            }
            if (source->Get(_node.m_type) != "button" || _handle == m_reload)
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

            const auto& _objects = session.Objects();
            for (size j = 0; j < _objects.size(); ++j)
            {
                if (_objects[j].m_id == _id)
                {
                    m_objects.push_back({ _handle, j });
                    m_tree.Resolve(_handle)->m_text = std::make_shared<const std::string>(_objects[j].m_name);
                }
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
            _bind("position", &Transform::m_position, 0.5f);
            _bind("rotation", &Transform::m_rotation, 5.f);
            _bind("scale", &Transform::m_scale, 0.1f);
        }
        Refresh();
    }

    void Workspace::Refresh()
    {
        const auto& _selected = m_session.Selected();
        for (const auto& object : m_objects)
        {
            m_tree.Resolve(object.m_button)->m_selected = &m_session.Objects()[object.m_index] == &_selected;
        }
        if (auto* _label = m_tree.Resolve(m_selection))
        {
            _label->m_text = std::make_shared<const std::string>(_selected.m_name);
        }
        if (auto* _label = m_tree.Resolve(m_component))
        {
            _label->m_text = std::make_shared<const std::string>(_selected.m_component);
        }
        for (const auto& field : m_fields)
        {
            const auto _value = (_selected.m_transform.*field.m_group).*field.m_axis;
            m_tree.Resolve(field.m_button)->m_text =
                std::make_shared<const std::string>(std::format("{}  {:.1f}", field.m_name, _value));
        }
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
        auto* _state = m_tree.Resolve(handle);
        if (!_state || !_state->m_style.m_enabled)
        {
            return;
        }
        for (const auto& field : m_fields)
        {
            if (field.m_button == handle)
            {
                auto _transform = m_session.Selected().m_transform;
                auto& _value = (_transform.*field.m_group).*field.m_axis;
                _value = std::round((_value + (decrease ? -field.m_step : field.m_step)) * 10.f) / 10.f;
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
        if (m_docking.Select(handle.m_index))
        {
            return;
        }
        for (const auto& object : m_objects)
        {
            if (object.m_button != handle)
            {
                continue;
            }
            m_session.Select(object.m_index);
            Refresh();
            return;
        }
    }
    void Workspace::Execute(Command command)
    {
        switch (command.m_action)
        {
        case Action::Undo:
            Undo();
            break;
        case Action::Redo:
            Redo();
            break;
        case Action::ResetTransform:
            m_session.Change({});
            Refresh();
            break;
        case Action::ShowPanel:
            m_docking.Select(command.m_panel);
            break;
        case Action::ResetLayout:
            m_docking.Reset();
            break;
        default:
            break;
        }
    }

    void Workspace::Arrange(Rect bounds)
    {
        m_docking.Arrange(m_tree, bounds);
        m_menu.Arrange(m_tree, bounds, m_session.CanUndo(), m_session.CanRedo());
    }

    void Workspace::Emit(DrawCommandBuffer& buffer)
    {
        m_tree.Emit(buffer);
        m_docking.Emit(buffer);
        if (m_tree.Resolve(m_grid))
        {
            const auto _b = m_tree.Bounds(m_grid.m_index);
            const FlintEngine::Color32 _line{ 38, 44, 54, 255 };
            for (si4 x = _b.m_width / 2 % 32; x < _b.m_width; x += 32)
            {
                buffer.m_commands.emplace_back(DrawRectangle{ { _b.m_x + x, _b.m_y, 1, _b.m_height }, _line });
            }
            for (si4 y = _b.m_height / 2 % 32; y < _b.m_height; y += 32)
            {
                buffer.m_commands.emplace_back(DrawRectangle{ { _b.m_x, _b.m_y + y, _b.m_width, 1 }, _line });
            }
            const auto& _position = m_session.Selected().m_transform.m_position;
            const auto _x = _b.m_width / 2 + static_cast<si4>(std::round(_position.X * 32));
            const auto _y = _b.m_height / 2 - static_cast<si4>(std::round(_position.Y * 32));
            if (_x >= 8 && _x + 8 < _b.m_width && _y >= 8 && _y + 8 < _b.m_height)
            {
                const Color32 _accent{ 106, 224, 219, 255 };
                buffer.m_commands.emplace_back(DrawRectangle{ { _b.m_x + _x - 8, _b.m_y + _y - 1, 17, 3 }, _accent });
                buffer.m_commands.emplace_back(DrawRectangle{ { _b.m_x + _x - 1, _b.m_y + _y - 8, 3, 17 }, _accent });
            }
        }
        m_menu.Emit(buffer);
    }
}
