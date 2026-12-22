#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include <algorithm>
#include "WorkspaceFile.h"
#include <charconv>
#include <cmath>
#include <stdexcept>
#include <unordered_set>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        template <typename T> T Number(FlintStd::string_view text, int base = 10)
        {
            T _number{};
            const auto _end = text.data() + text.size();
            FlintStd::from_chars_result _result;
            if constexpr (FlintStd::is_integral_v<T>)
            {
                _result = FlintStd::from_chars(text.data(), _end, _number, base);
            }
            else
            {
                _result = FlintStd::from_chars(text.data(), _end, _number);
            }
            if (_result.ec != FlintStd::errc{} || _result.ptr != _end || !FlintStd::isfinite(_number))
            {
                throw FlintStd::runtime_error("Invalid number");
            }
            return _number;
        }

        FlintStd::string Quoted(FlintStd::string_view text)
        {
            if (text.size() < 2 || text.front() != '"' || text.find('"', 1) != text.size() - 1)
            {
                throw FlintStd::runtime_error("Expected quoted text");
            }
            return FlintStd::string(text.substr(1, text.size() - 2));
        }

        void SkipSpace(FlintStd::string_view& text);

        ShadowId ReadShadow(Definition& def, FlintStd::string_view text)
        {
            if (text == "none")
            {
                return {};
            }
            const auto _pixels = [&]()
            {
                const auto _part = text.substr(0, text.find_first_of(" \r\n\t"));
                if (!_part.ends_with("px"))
                {
                    throw FlintStd::runtime_error("Expected box-shadow offsets and blur in px");
                }
                text.remove_prefix(_part.size());
                SkipSpace(text);
                return Number<si4>(_part.substr(0, _part.size() - 2));
            };
            const auto _x = _pixels();
            const auto _y = _pixels();
            const auto _blur = _pixels();
            if (_blur < 0 || !text.starts_with('#') || (text.size() != 7 && text.size() != 9))
            {
                throw FlintStd::runtime_error("Expected non-negative blur and #RRGGBB or #RRGGBBAA");
            }
            const auto _rgb = Number<ui4>(text.substr(1, 6), 16);
            const auto _alpha = text.size() == 9 ? Number<ui4>(text.substr(7), 16) : 255u;
            def.shadows.push_back({ _x, _y, _blur, { static_cast<ui1>(_rgb >> 16), static_cast<ui1>(_rgb >> 8),
                                                     static_cast<ui1>(_rgb), static_cast<ui1>(_alpha) } });
            return { static_cast<ui4>(def.shadows.size()) };
        }

        Value ReadValue(Definition& def, FlintStd::string_view name, FlintStd::string_view text)
        {
            if (name == "box-shadow")
            {
                return ReadShadow(def, text);
            }
            if (name == "border-radius")
            {
                if (text.ends_with("px"))
                {
                    const auto _radius = Number<si4>(text.substr(0, text.size() - 2));
                    if (_radius >= 0)
                    {
                        return Pixels{ _radius };
                    }
                }
                throw FlintStd::runtime_error("Expected non-negative border-radius in pixels");
            }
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
                throw FlintStd::runtime_error("Expected pixels or percentage");
            }
            if (name == "background" && text == "transparent")
            {
                return Color32{ 0, 0, 0, 0 };
            }
            if (name == "color" || name == "background")
            {
                if (text.size() != 7 || !text.starts_with('#'))
                {
                    throw FlintStd::runtime_error("Expected #RRGGBB");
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
                throw FlintStd::runtime_error("Expected boolean");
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

        FlintStd::string_view Name(FlintStd::string_view& text)
        {
            const auto _end =
                text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
            const auto _name = text.substr(0, _end);
            if (_name.empty())
            {
                throw FlintStd::runtime_error("Expected name");
            }
            text.remove_prefix(_name.size());
            return _name;
        }

        struct Rule
        {
            enum Specificity { Type, Class, Id } specificity = Type;
            FlintStd::string_view selector;
            FlintEngine::List<Property> properties;

            bool Matches(const Definition& def, const Element& node) const
            {
                if (specificity != Class)
                {
                    return def.Get(specificity == Id ? node.id : node.type) == selector;
                }
                for (ui4 i = 0; i < node.classCount; ++i)
                {
                    if (def.Get(def.classes[node.classStart + i]) == selector)
                    {
                        return true;
                    }
                }
                return false;
            }
        };

        void SkipSpace(FlintStd::string_view& text)
        {
            text.remove_prefix(FlintStd::min(text.size(), text.find_first_not_of(" \t\r\n")));
        }

        bool Consume(FlintStd::string_view& text, char token)
        {
            SkipSpace(text);
            if (!text.starts_with(token))
            {
                return false;
            }
            text.remove_prefix(1);
            SkipSpace(text);
            return true;
        }

        void ApplyStyles(Definition& def, FlintStd::string_view text)
        {
            SkipSpace(text);
            if (text.empty())
            {
                return;
            }
            FlintEngine::List<Rule> _rules;
            while (!text.empty())
            {
                auto& _rule = _rules.emplace_back();
                if (text.starts_with('.') || text.starts_with('#'))
                {
                    _rule.specificity = text.front() == '#' ? Rule::Id : Rule::Class;
                    text.remove_prefix(1);
                }
                _rule.selector = Name(text);
                if (!Consume(text, '{'))
                {
                    throw FlintStd::runtime_error("Expected '{' after style selector");
                }
                while (!Consume(text, '}'))
                {
                    const auto _name = Name(text);
                    if (_name != "width" && _name != "height" && _name != "color" && _name != "background" &&
                        _name != "border-radius" && _name != "box-shadow")
                    {
                        throw FlintStd::runtime_error(("Unknown style property " + FlintStd::string(_name)).c_str());
                    }
                    if (!Consume(text, ':'))
                    {
                        throw FlintStd::runtime_error("Expected ':' after style property");
                    }
                    auto _value = text.substr(0, text.find_first_of(";}"));
                    text.remove_prefix(_value.size());
                    _value = _value.substr(0, _value.find_last_not_of(" \r\n\t") + 1);
                    _rule.properties.push_back({ def.AddString(FlintStd::string(_name)), ReadValue(def, _name, _value) });
                    if (!Consume(text, ';') && !text.starts_with('}'))
                    {
                        throw FlintStd::runtime_error("Expected ';' or '}' after style value");
                    }
                }
            }

            FlintStd::stable_sort(_rules.begin(), _rules.end(), [](const Rule& left, const Rule& right)
            {
                return left.specificity < right.specificity;
            });
            // NOTE: Tree applies properties in sequence. Keep inline declarations last.
            FlintEngine::List<Property> _properties;
            for (auto& node : def.elements)
            {
                const auto _start = static_cast<ui4>(_properties.size());
                for (const auto& rule : _rules)
                {
                    if (rule.Matches(def, node))
                    {
                        _properties.insert(_properties.end(), rule.properties.begin(), rule.properties.end());
                    }
                }
                const auto _first = def.properties.begin() + node.propertyStart;
                _properties.insert(_properties.end(), _first, _first + node.propertyCount);
                node.propertyStart = _start;
                node.propertyCount = static_cast<ui4>(_properties.size()) - _start;
            }
            def.properties.swap(_properties);
        }

        void Space(FlintStd::string_view& text)
        {
            const auto _start = text.find_first_not_of(' ');
            if (!_start || _start == text.npos)
            {
                throw FlintStd::runtime_error("Expected space and value");
            }
            text.remove_prefix(_start);
        }
    }

    FlintStd::shared_ptr<const Definition> Parse(FlintStd::string_view source, FlintStd::string_view styles)
    {
        auto _def = FlintStd::make_shared<Definition>();
        FlintEngine::List<Index> _path;
        FlintStd::unordered_set<FlintStd::string_view> _ids;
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
                    throw FlintStd::runtime_error("Expected one root and four-space indentation");
                }
                _text.remove_prefix(_indent);
                if (_text.starts_with('@'))
                {
                    if (!_depth || _depth != _path.size())
                    {
                        throw FlintStd::runtime_error("Properties must precede children");
                    }
                    _text.remove_prefix(1);
                    Space(_text);
                    const auto _name = Name(_text);
                    Space(_text);
                    _def->properties.push_back({ _def->AddString(FlintStd::string(_name)), ReadValue(*_def, _name, _text) });
                    ++_def->elements.back().propertyCount;
                    continue;
                }

                _path.resize(_depth);
                Element _node;
                if (_depth)
                {
                    _node.parent = _path.back();
                }
                _node.type = _def->AddString(FlintStd::string(Name(_text)));
                if (_text.starts_with('#'))
                {
                    _text.remove_prefix(1);
                    const auto _id = Name(_text);
                    if (!_ids.insert(_id).second)
                    {
                        throw FlintStd::runtime_error("Duplicate ID");
                    }
                    _node.id = _def->AddString(FlintStd::string(_id));
                }
                _node.classStart = static_cast<ui4>(_def->classes.size());
                while (_text.starts_with('.'))
                {
                    _text.remove_prefix(1);
                    _def->classes.push_back(_def->AddString(FlintStd::string(Name(_text))));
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
                throw FlintStd::runtime_error("Missing root");
            }
        }
        catch (const FlintStd::runtime_error& error)
        {
            throw FlintStd::runtime_error(("Line " + FlintStd::to_string(_line) + ": " + error.what()).c_str());
        }
        ApplyStyles(*_def, styles);
        return _def;
    }

}
