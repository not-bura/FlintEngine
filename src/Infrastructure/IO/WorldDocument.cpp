#include "Application/Scene/WorldDocument.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Scene/SceneData.h"
#include "Domain/Std/Text.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Runtime
{
    namespace
    {
        using Stream = std::istringstream;

        void Require(bool valid, const std::string& reason)
        {
            if (!valid)
            {
                throw std::runtime_error(reason);
            }
        }

        std::string Trim(const std::string& text)
        {
            const auto _start = text.find_first_not_of(" \r");
            return _start == std::string::npos ? "" : text.substr(_start, text.find_last_not_of(" \r") - _start + 1);
        }

        std::string Quote(const std::string& value)
        {
            std::ostringstream _out;
            _out << std::quoted(value);
            return _out.str();
        }

        UTF8Text NativeText(const std::string& text)
        {
            return UTF8Text(FlintStd::FromNativeString(text));
        }

        bool End(Stream& input)
        {
            input >> std::ws;
            return input.eof();
        }

        std::string StringValue(Stream& input)
        {
            std::string _value;
            input >> std::ws;
            Require(input.peek() == '"' && bool(input >> std::quoted(_value)), "Expected quoted text");
            Require(SceneData::ValidName(NativeText(_value)) || _value.empty(), "Invalid text");
            return _value;
        }

        bool Number(const std::string& literal, sf4& value)
        {
            Stream _in(literal);
            _in.imbue(std::locale::classic());
            return bool(_in >> value) && std::isfinite(value) && End(_in);
        }

        void ValidateLiteral(Stream& input, ::size depth)
        {
            Require(depth < 32, "Array nesting limit");
            input >> std::ws;
            if (input.peek() == '"')
            {
                StringValue(input);
                return;
            }
            if (input.peek() == '[')
            {
                input.get();
                input >> std::ws;
                if (input.peek() != ']')
                {
                    for (;;)
                    {
                        ValidateLiteral(input, depth + 1);
                        input >> std::ws;
                        if (input.peek() != ',')
                        {
                            break;
                        }
                        input.get();
                    }
                }
                Require(input.get() == ']', "Expected ]");
                return;
            }
            std::string _token;
            while (input.peek() != EOF &&
                   std::string_view(" ,](").find(static_cast<char>(input.peek())) == std::string_view::npos)
            {
                _token += static_cast<char>(input.get());
            }
            if (_token == "asset" || _token == "entity" || _token == "component")
            {
                Require(input.get() == '(' && !StringValue(input).empty(), "Invalid reference");
                if (_token == "component")
                {
                    ui4 _id{};
                    Require(input.get() == ',' && bool(input >> std::ws) && input.peek() != '-' && bool(input >> _id),
                            "Invalid component ID");
                }
                input >> std::ws;
                Require(input.get() == ')', "Expected )");
                return;
            }
            sf4 _value{};
            Require(_token == "true" || _token == "false" || Number(_token, _value), "Invalid literal");
        }

        std::string StripComment(const std::string& line)
        {
            bool _quoted = false;
            for (::size i = 0; i < line.size(); ++i)
            {
                if (_quoted && line[i] == '\\')
                {
                    ++i;
                }
                else if (line[i] == '"')
                {
                    _quoted = !_quoted;
                }
                else if (!_quoted && line[i] == '#')
                {
                    return line.substr(0, i);
                }
            }
            return line;
        }

        void Print(std::ostream& output, const WorldBlock& block, const std::string& indent)
        {
            for (const auto& property : block.properties)
            {
                output << indent << property.key << " = " << property.literal << '\n';
            }
            for (const auto& child : block.children)
            {
                if (indent.empty())
                {
                    output << '\n';
                }
                output << indent
                       << (child.type.find_first_of(" #=:\"[],()") != std::string::npos ? Quote(child.type)
                                                                                        : child.type);
                if (!child.name.empty())
                {
                    output << ' ' << std::quoted(child.name);
                }
                output << ":\n";
                Print(output, child, indent + "    ");
            }
        }

        Vector3 Vector(const std::string& literal)
        {
            Stream _input(literal);
            _input.imbue(std::locale::classic());
            Vector3 _result;
            char _a{}, _b{}, _c{}, _d{};
            Require(bool(_input >> _a >> _result.X >> _b >> _result.Y >> _c >> _result.Z >> _d) && _a == '[' &&
                        _b == ',' && _c == ',' && _d == ']' && End(_input) && std::abs(_result.X) <= 1e7f &&
                        std::abs(_result.Y) <= 1e7f && std::abs(_result.Z) <= 1e7f,
                    "Expected three transform values");
            return _result;
        }

        void LoadObject(SceneObject& object, const WorldBlock& block)
        {
            object.name = NativeText(block.name);
            Require(SceneData::ValidName(object.name), "Invalid entity name");
            object.component = UTF8Text("Transform");
            ComponentData _data;
            bool _transform = false;
            for (const auto& child : block.children)
            {
                if (child.type == "Transform")
                {
                    Require(!_transform, "Duplicate Transform");
                    _transform = true;
                    auto& _t = object.transform;
                    if (auto* _value = child.Find("position"))
                    {
                        _t.position = Vector(*_value);
                    }
                    if (auto* _value = child.Find("rotation"))
                    {
                        _t.rotation = Vector(*_value);
                    }
                    if (auto* _value = child.Find("scale"))
                    {
                        _t.scale = Vector(*_value);
                    }
                    continue;
                }
                const auto _type = NativeText(child.type);
                // NOTE: Legacy inspectors address only the first instance of each type.
                if (object.component == _type ||
                    std::find(_data.types.begin(), _data.types.end(), _type) != _data.types.end())
                {
                    continue;
                }
                if (object.component == "Transform")
                {
                    object.component = _type;
                }
                else
                {
                    _data.types.push_back(_type);
                }
                for (const auto& field : child.properties)
                {
                    sf4 _value{};
                    if (field.literal == "true" || field.literal == "false")
                    {
                        _data.values.push_back({ _type, NativeText(field.key), field.literal == "true" ? 1.f : 0.f });
                    }
                    else if (field.key != "id" && Number(field.literal, _value))
                    {
                        _data.values.push_back({ _type, NativeText(field.key), _value });
                    }
                }
            }
            Require(_data.types.size() <= 31 && _data.values.size() <= 256, "Component limit exceeded");
            object.SetData(std::move(_data));
        }

        WorldBlock* ParseEntry(WorldBlock& parent, const std::string& body)
        {
            if (body.front() == '"')
            {
                Stream _type(body);
                WorldBlock _block;
                _block.type = StringValue(_type);
                Require(!_block.type.empty() && _block.type != "Entity" && _type.get() == ':' && End(_type),
                        "Invalid quoted component");
                return &parent.children.emplace_back(std::move(_block));
            }

            const auto _split = body.find_first_of(" =:");
            const auto _key = body.substr(0, _split);
            Require(!_key.empty() && _split != std::string::npos && SceneData::ValidName(NativeText(_key)) &&
                        _key.find_first_of("\"[],()") == std::string::npos,
                    "Invalid key");
            auto _tail = Trim(body.substr(_split));
            if (body.back() != ':')
            {
                Require(!_tail.empty() && _tail.front() == '=' && !parent.Find(_key), "Expected unique property");
                auto _value = Trim(_tail.substr(1));
                Stream _literal(_value);
                ValidateLiteral(_literal, 0);
                Require(End(_literal), "Unexpected data");
                parent.properties.push_back({ _key, std::move(_value) });
                return nullptr;
            }

            _tail = Trim(_tail.substr(0, _tail.size() - 1));
            WorldBlock _block;
            _block.type = _key;
            if (!_tail.empty())
            {
                Stream _name(_tail);
                _block.name = StringValue(_name);
                Require(!_block.name.empty() && End(_name), "Invalid block name");
            }
            return &parent.children.emplace_back(std::move(_block));
        }
    }

    const std::string* WorldBlock::Find(const std::string& key) const
    {
        for (const auto& field : properties)
        {
            if (field.key == key)
            {
                return &field.literal;
            }
        }
        return nullptr;
    }

    std::string WorldBlock::Text(const std::string& key) const
    {
        const auto* _literal = Find(key);
        Require(_literal != nullptr, "Missing " + key);
        Stream _input(*_literal);
        auto _value = StringValue(_input);
        Require(!_value.empty() && End(_input), "Invalid " + key);
        return _value;
    }

    WorldBlock WorldBlock::WithOverrides(const WorldBlock& local) const
    {
        Require(type == local.type, "Incompatible settings type");
        auto _result = *this;
        _result.name = local.name;
        for (const auto& field : local.properties)
        {
            _result.Set(field.key, field.literal);
        }
        // NOTE: Match repeated settings by type, label and occurrence, preserving source order.
        std::vector<bool> _used(children.size());
        for (const auto& child : local.children)
        {
            ::size _index = 0;
            while (_index < children.size() &&
                   (_used[_index] || children[_index].type != child.type || children[_index].name != child.name))
            {
                ++_index;
            }
            if (_index == children.size())
            {
                _result.children.push_back(child);
                continue;
            }
            _used[_index] = true;
            _result.children[_index] = children[_index].WithOverrides(child);
        }
        return _result;
    }

    void WorldBlock::Set(const std::string& key, std::string literal)
    {
        for (auto& field : properties)
        {
            if (field.key == key)
            {
                field.literal = std::move(literal);
                return;
            }
        }
        properties.push_back({ key, std::move(literal) });
    }

    WorldBlock WorldDocument::Parse(const UTF8Text& text)
    {
        WorldBlock _root;
        std::vector<WorldBlock*> _stack{ &_root };
        Stream _input(FlintStd::NativeString(text.View()));
        std::string _line;
        ::size _number = 0;
        try
        {
            while (std::getline(_input, _line))
            {
                ++_number;
                _line = StripComment(_line);
                const auto _body = Trim(_line);
                if (_body.empty())
                {
                    continue;
                }
                const auto _spaces = _line.find_first_not_of(' ');
                const auto _depth = _spaces / 4;
                Require(_spaces % 4 == 0 && _depth < _stack.size() && _depth <= 64 &&
                            _line.find('\t') == std::string::npos,
                        "Invalid indentation");
                _stack.resize(_depth + 1);
                auto& _parent = *_stack.back();
                if (auto* _child = ParseEntry(_parent, _body))
                {
                    _stack.push_back(_child);
                }
            }
            const auto* _format = _root.Find("format");
            Require(_format && *_format == "1", "Unsupported format");
        }
        catch (const std::runtime_error& error)
        {
            throw std::runtime_error("Flint data line " + std::to_string(_number) + ": " + error.what());
        }
        return _root;
    }

    const WorldBlock* WorldDocument::Component(const std::string& type, const std::string& name) const
    {
        for (const auto& block : root.children)
        {
            if (block.type == type && block.name == name)
            {
                return &block;
            }
        }
        return nullptr;
    }

    SceneData WorldDocument::Read(const UTF8Text& text, FlintStd::shared_ptr<const WorldDocument>* world)
    {
        auto _world = std::make_shared<WorldDocument>();
        auto& _root = _world->root;
        _root = Parse(text);
        _root.Text("id");
        _root.Text("name");
        std::map<std::string, std::vector<::size>> _children;
        std::map<std::string, ::size> _ids;
        auto _blocks = std::move(_root.children);
        _root.children.clear();
        for (auto& block : _blocks)
        {
            if (block.type != "Entity")
            {
                _root.children.push_back(std::move(block));
                continue;
            }
            const auto _index = _world->entities.size();
            _world->entities.push_back(std::move(block));
            const auto& _block = _world->entities.back();
            const auto _id = _block.Text("id");
            Require(_ids.emplace(_id, _index).second && _ids.size() <= 4096, "Duplicate ID or entity limit exceeded");
            _children[_block.Find("parent") ? _block.Text("parent") : ""].push_back(_index);
        }
        SceneData _scene;
        const auto _visit = [&](auto& visit, const std::string& id, ui4 depth) -> void
        {
            for (auto index : _children[id])
            {
                Require(depth <= 64, "Hierarchy too deep");
                const auto& _block = _world->entities[index];
                SceneObject _object;
                const auto _key = _block.Text("id");
                _object.id = NativeText(_key);
                _object.depth = depth;
                _object.sourceIndex = index + 1;
                LoadObject(_object, _block);
                _scene.objects.push_back(std::move(_object));
                visit(visit, _key, depth + 1);
            }
        };
        _visit(_visit, "", 0);
        Require(_scene.objects.size() == _ids.size(), "Missing parent or hierarchy cycle");
        if (world)
        {
            *world = std::move(_world);
        }
        return _scene;
    }

    UTF8Text WorldDocument::Write(Span<const SceneObject> objects) const
    {
        std::ostringstream _out;
        _out.imbue(std::locale::classic());
        Print(_out, root, "");
        std::vector<std::string> _parents;
        for (const auto& object : objects)
        {
            WorldBlock _entity;
            if (object.sourceIndex)
            {
                _entity = entities.at(object.sourceIndex - 1);
            }
            const auto _id = FlintStd::NativeString(object.id.View());
            _entity.Set("id", Quote(_id));
            Require(object.depth <= _parents.size() && object.depth <= 64, "Invalid entity depth");
            _parents.resize(object.depth);
            if (object.depth)
            {
                _entity.Set("parent", Quote(_parents.back()));
            }
            else
            {
                std::erase_if(_entity.properties, [](const auto& field) { return field.key == "parent"; });
            }
            _parents.push_back(_id);
            std::erase_if(_entity.children,
                          [&](const auto& block)
                          {
                              const auto _type = NativeText(block.type);
                              return !object.Has(_type.View());
                          });
            const auto _ensure = [&](const std::string& type) -> WorldBlock&
            {
                for (auto& child : _entity.children)
                {
                    if (child.type == type)
                    {
                        return child;
                    }
                }
                WorldBlock _added;
                _added.type = type;
                _entity.children.push_back(std::move(_added));
                return _entity.children.back();
            };
            const auto _setVector = [&](const std::string& key, const Vector3& value, sf4 initial)
            {
                if (value.X == initial && value.Y == initial && value.Z == initial)
                {
                    for (auto& child : _entity.children)
                    {
                        if (child.type == "Transform")
                        {
                            std::erase_if(child.properties, [&](const auto& field) { return field.key == key; });
                        }
                    }
                    return;
                }
                std::ostringstream _literal;
                _literal.imbue(std::locale::classic());
                _literal << std::setprecision(9) << '[' << value.X << ", " << value.Y << ", " << value.Z << ']';
                _ensure("Transform").Set(key, _literal.str());
            };
            _setVector("position", object.transform.position, 0);
            _setVector("rotation", object.transform.rotation, 0);
            _setVector("scale", object.transform.scale, 1);
            _ensure(FlintStd::NativeString(object.component.View()));
            for (const auto& type : object.Additional())
            {
                _ensure(FlintStd::NativeString(type.View()));
            }
            for (const auto& field : object.Values())
            {
                auto& _child = _ensure(FlintStd::NativeString(field.type.View()));
                const auto _key = FlintStd::NativeString(field.key.View());
                const auto* _old = _child.Find(_key);
                sf4 _number{};
                if (_old && (*_old == "true" || *_old == "false"))
                {
                    _child.Set(_key, field.value == 0 ? "false" : "true");
                    continue;
                }
                if (_old && Number(*_old, _number) && _number == field.value)
                {
                    continue;
                }
                std::ostringstream _literal;
                _literal.imbue(std::locale::classic());
                _literal << std::setprecision(9) << field.value;
                _child.Set(_key, _literal.str());
            }
            _out << "\nEntity " << std::quoted(FlintStd::NativeString(object.name.View())) << ":\n";
            Print(_out, _entity, "    ");
        }
        return NativeText(_out.str());
    }
}
