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

}
