#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Assembly.h"
#include "SceneApi.h"
#include "Jit.h"
#include "Graph.h"
#include <bit>
#include "ParseFloat.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

namespace FlintEngine::Script
{
    class Compiler
    {
        using Text = FlintStd::string_view;
        struct Value
        {
            ui1 reg;
            Text type;
        };
        using Fields = FlintEngine::List<FlintStd::pair<Text, Text>>;
        FlintEngine::List<Text> m_names;
        Text m_callback, m_return;
        FlintStd::map<Text, FlintStd::pair<Text, Text>> m_signatures;
        FlintStd::map<FlintStd::string, SceneField> m_fields;
        FlintStd::map<FlintStd::string, SceneField> m_components;
        Text m_rest;
        size m_length;
        FlintStd::string m_bytes;
        FlintStd::map<Text, Fields> m_structs;
        FlintStd::map<Text, FlintStd::map<Text, si4>> m_enums;
        FlintStd::map<Text, ui4> m_symbols;
        FlintStd::map<FlintStd::string, Value> m_vars;
        FlintEngine::List<Instruction> m_body;
        FlintEngine::List<Instruction> m_constants;
        ui4 m_next{};
        void Check(bool valid) const
        {
            if (!valid)
            {
                throw FlintStd::runtime_error(("Syntax, type or limit error at byte " +
                                         FlintStd::to_string(m_length - m_rest.size())).c_str());
            }
        }
        void Skip()
        {
            while (true)
            {
                const auto _pos = m_rest.find_first_not_of(" \r\n\t");
                m_rest.remove_prefix(_pos == Text::npos ? m_rest.size() : _pos);
                if (!m_rest.starts_with("//"))
                {
                    break;
                }
                const auto _end = m_rest.find('\n');
                m_rest.remove_prefix(_end == Text::npos ? m_rest.size() : _end);
            }
        }
        static bool Letter(char c)
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        }
        static bool Digit(char c)
        {
            return c >= '0' && c <= '9';
        }
        bool Take(Text token)
        {
            Skip();
            if (!m_rest.starts_with(token))
            {
                return false;
            }
            if (Letter(token.ByteAt(0)) && m_rest.size() > token.size() &&
                (Letter(m_rest.ByteAt(token.size())) || Digit(m_rest.ByteAt(token.size()))))
            {
                return false;
            }
            m_rest.remove_prefix(token.size());
            return true;
        }
        void Need(Text token)
        {
            Check(Take(token));
        }
        Text Id()
        {
            Skip();
            Check(!m_rest.empty() && Letter(m_rest.ByteAt(0)));
            size _n = 1;
            while (_n < m_rest.size() && (Letter(m_rest.ByteAt(_n)) || Digit(m_rest.ByteAt(_n))))
            {
                ++_n;
            }
            Check(_n <= 255);
            auto _name = m_rest.substr(0, _n);
            m_rest.remove_prefix(_n);
            return _name;
        }
        void Name(Text name)
        {
            m_bytes.push_back(static_cast<UTF8Byte>(name.size()));
            m_bytes.append(name);
        }
        void Symbol(Text name)
        {
            Check(m_symbols.size() < 256 && name != "sin" && name != "cos" && name != "property" &&
                  name != "setProperty" && name != "has" && name != "entity" && name != "mod" && name != "store" &&
                  name != "held" && name != "read" &&
                  m_symbols.emplace(name, static_cast<ui4>(m_symbols.size())).second);
        }
        Value Allocate(Text type)
        {
            Check(m_next < 256);
            return { static_cast<ui1>(m_next++), type };
        }
        Value Emit(Op op, Text type, ui1 a = 0, ui1 b = 0, ui4 data = 0)
        {
            auto _dst = Allocate(type);
            (op == Op::Literal ? m_constants : m_body).push_back({ op, _dst.reg, a, b, data });
            return _dst;
        }
        bool IsScalar(Text type) const
        {
            if (type == "float" || type == "bool" || m_enums.contains(type))
            {
                return true;
            }
            for (const auto& _item : SceneConstants)
            {
                if (_item.type == type)
                {
                    return true;
                }
            }
            return false;
        }
        Text Scalar()
        {
            const auto _type = Id();
            Check(IsScalar(_type));
            return _type;
        }
        si4 Constant(Text type, Text name) const
        {
            if (m_enums.contains(type))
            {
                const auto& _values = m_enums.at(type);
                return _values.contains(name) ? _values.at(name) : -1;
            }
            if (type == "Key")
            {
                if (name.size() == 1 && name.ByteAt(0) >= 'A' && name.ByteAt(0) <= 'Z')
                {
                    return name.ByteAt(0);
                }
                if (name.size() == 2 && name.ByteAt(0) == 'D' && Digit(name.ByteAt(1)))
                {
                    return name.ByteAt(1);
                }
            }
            for (const auto& _item : SceneConstants)
            {
                if (_item.type == type && _item.name == name)
                {
                    return static_cast<si4>(_item.value);
                }
            }
            return -1;
        }
        FlintStd::string Path(Text name)
        {
            FlintStd::string _path(name);
            while (Take("."))
            {
                _path += ".";
                _path += Id();
            }
            return _path;
        }
        void BindFields(Text callback)
        {
            m_fields.clear();
            if (callback == "UpdateEntity")
            {
                m_fields = m_components;
            }
            for (const auto& _field : SceneFields)
            {
                if (_field.callback == callback)
                {
                    Check(m_fields.emplace(_field.name, _field).second);
                }
            }
            const auto _bind = [&](Text type, Text root, si4 input, si4 output, size limit)
            {
                if (!m_structs.contains(type))
                {
                    return;
                }
                Check(m_structs.at(type).size() <= limit);
                for (const auto& [_name, _kind] : m_structs.at(type))
                {
                    m_fields.emplace(FlintStd::string(root) + "." + FlintStd::string(_name),
                                     SceneField{ callback, _name, input, output, _kind });
                    if (input >= 0)
                    {
                        ++input;
                    }
                    if (output >= 0)
                    {
                        ++output;
                    }
                }
            };
            if (callback == "OnKey")
            {
                _bind("TraceState", "trace", 16, 16, 7);
            }
            if (callback == "TraceInit")
            {
                _bind("TraceState", "trace", -1, 0, 7);
            }
            if (callback == "TraceParameters")
            {
                _bind("TraceState", "trace", 0, -1, 7);
                _bind("TracePayload", "payload", -1, 0, 14);
            }
        }
        Value ReadField(const SceneField& field)
        {
            Check(field.input >= 0);
            return Emit(Op::LoadInput, field.type, 0, 0, static_cast<ui4>(field.input));
        }
        Value Variable(Text name)
        {
            const auto _key = Path(name);
            if (m_fields.contains(_key))
            {
                return ReadField(m_fields.at(_key));
            }
            if (_key == "input.held" || _key == "input.axis")
            {
                Check(m_callback == "UpdateEntity");
                Need("(");
                const auto _keyCode = [&]()
                {
                    Need("Key");
                    Need(".");
                    const auto _code = Constant("Key", Id());
                    Check(_code >= 0);
                    return static_cast<ui4>(_code);
                };
                if (_key == "input.held")
                {
                    const auto _code = _keyCode();
                    Need(")");
                    return Emit(Op::LoadKey, "bool", 0, 0, _code);
                }
                ui4 _positive{}, _negative{};
                if (Take("\"Horizontal\""))
                {
                    _positive = 'D';
                    _negative = 'A';
                }
                else if (Take("\"Vertical\""))
                {
                    _positive = 'W';
                    _negative = 'S';
                }
                else
                {
                    _positive = _keyCode();
                    Need(",");
                    _negative = _keyCode();
                }
                Need(")");
                const auto _a = Emit(Op::LoadKey, "float", 0, 0, _positive);
                const auto _b = Emit(Op::LoadKey, "float", 0, 0, _negative);
                return Emit(Op::Sub, "float", _a.reg, _b.reg);
            }
            if (_key.size() > name.size())
            {
                const auto _value = Constant(name, Text(_key).substr(name.size() + 1));
                if (_value >= 0)
                {
                    return Emit(Op::Literal, name, 0, 0, FlintStd::bit_cast<ui4>(static_cast<sf4>(_value)));
                }
            }
            Check(m_vars.contains(_key));
            return m_vars.at(_key);
        }
        void AssignField(const SceneField& field)
        {
            Check(field.output >= 0);
            const bool _add = Take("+=");
            const bool _sub = !_add && Take("-=");
            if (!_add && !_sub)
            {
                Need("=");
            }
            auto _value = Expr(0);
            Check(_value.type == field.type);
            if (_add || _sub)
            {
                Check(field.type == "float");
                const auto _old = ReadField(field);
                _value = Emit(_add ? Op::Add : Op::Sub, "float", _old.reg, _value.reg);
            }
            m_body.push_back({ Op::StoreOutput, 0, _value.reg, 0, static_cast<ui4>(field.output) });
            Need(";");
        }
        Value Atom(int depth)
        {
            if (Take("("))
            {
                auto _x = Expr(depth + 1);
                Need(")");
                return _x;
            }
            if (Take("-"))
            {
                auto _x = Expr(depth + 1, 4);
                Check(_x.type == "float");
                return Emit(Op::Neg, "float", _x.reg);
            }
            if (Take("true"))
            {
                return Emit(Op::Literal, "bool", 0, 0, FlintStd::bit_cast<ui4>(1.f));
            }
            if (Take("false"))
            {
                return Emit(Op::Literal, "bool");
            }
            Check(!m_rest.empty());
            if (Digit(m_rest.ByteAt(0)) || m_rest.ByteAt(0) == '.')
            {
                sf4 _x{};
                auto _result = ParseFloat(m_rest.data(), m_rest.data() + m_rest.size(), _x);
                Check(_result.ec == FlintStd::errc{} && FlintStd::isfinite(_x));
                m_rest.remove_prefix(_result.ptr - m_rest.data());
                return Emit(Op::Literal, "float", 0, 0, FlintStd::bit_cast<ui4>(_x));
            }
            auto _name = Id();
            if (!Take("("))
            {
                return Variable(_name);
            }
            if (_name == "has" || _name == "entity" || _name == "property" || _name == "setProperty")
            {
                Need("\"");
                const auto _end = m_rest.find('"');
                Check(_end > 0 && _end <= 128);
                m_names.push_back(m_rest.substr(0, _end));
                m_rest.remove_prefix(_end + 1);
                if (_name == "property" || _name == "setProperty")
                {
                    Check(m_names.back().find('.') != Text::npos);
                    const auto _id = static_cast<ui4>(m_names.size() - 1);
                    ui1 _src = 0;
                    if (_name == "setProperty")
                    {
                        Need(",");
                        const auto _value = Expr(depth + 1);
                        Check(_value.type == "float");
                        _src = _value.reg;
                    }
                    Need(")");
                    return Emit(_name == "property" ? Op::Property : Op::SetProperty, "float", _src, 0, _id);
                }
                Need(")");
                return Emit(_name == "has" ? Op::Has : Op::Entity, "bool", 0, 0, static_cast<ui4>(m_names.size() - 1));
            }
            auto _x = Expr(depth + 1);
            if (m_signatures.contains(_name))
            {
                const auto [_input, _output] = m_signatures.at(_name);
                Check(_input == _x.type);
                Need(")");
                return Emit(Op::Call, _output, _x.reg, 0, m_symbols.at(_name));
            }
            Check(_x.type == "float");
            // A literal index has no other uses. Release its register before compiling the value.
            if ((_name == "read" || _name == "held" || _name == "store") && !m_constants.empty() &&
                m_constants.back().dst == _x.reg && _x.reg + 1u == m_next)
            {
                const auto _slot = FlintStd::bit_cast<sf4>(m_constants.back().data);
                Check(_slot >= 0 && _slot < 256 && static_cast<sf4>(static_cast<ui4>(_slot)) == _slot);
                const auto _index = static_cast<ui4>(_slot);
                m_constants.pop_back();
                --m_next;
                if (_name == "store")
                {
                    Need(",");
                    const auto _value = Expr(depth + 1);
                    Check(_value.type == "float");
                    Need(")");
                    m_body.push_back({ Op::StoreOutput, 0, _value.reg, 0, _index });
                    return Emit(Op::Copy, "float", _value.reg);
                }
                Need(")");
                return Emit(_name == "read" ? Op::LoadInput : Op::LoadKey, "float", 0, 0, _index);
            }
            if (_name == "store" || _name == "mod")
            {
                Need(",");
                auto _y = Expr(depth + 1);
                Check(_y.type == "float");
                Need(")");
                return Emit(_name == "store" ? Op::Write : Op::Mod, "float", _x.reg, _y.reg);
            }
            Need(")");
            if (_name == "read" || _name == "held")
            {
                return Emit(_name == "read" ? Op::Read : Op::Held, "float", _x.reg);
            }
            if (_name == "sin" || _name == "cos")
            {
                return Emit(_name == "sin" ? Op::Sin : Op::Cos, "float", _x.reg);
            }
            Check(m_symbols.contains(_name));
            return Emit(Op::Call, "float", _x.reg, 0, m_symbols.at(_name));
        }
        Value Expr(int depth, int minimum = 1)
        {
            Check(depth < 96);
            auto _x = Atom(depth);
            while (true)
            {
                Skip();
                if (m_rest.empty())
                {
                    break;
                }
                const auto _c = m_rest.ByteAt(0);
                const int _level = (_c == '*' || _c == '/')                               ? 3
                                   : (_c == '+' || _c == '-')                             ? 2
                                   : (_c == '<' || _c == '>' || m_rest.starts_with("==")) ? 1
                                                                                          : 0;
                if (_level < minimum)
                {
                    break;
                }
                m_rest.remove_prefix(_c == '=' ? 2 : 1);
                auto _y = Expr(depth + 1, _level + 1);
                Check(!m_structs.contains(_x.type) && _x.type == _y.type && (_c == '=' || _x.type == "float"));
                if (_c == '>')
                {
                    FlintStd::swap(_x, _y);
                }
                const auto _op = _c == '+'   ? Op::Add
                                 : _c == '-' ? Op::Sub
                                 : _c == '*' ? Op::Mul
                                 : _c == '/' ? Op::Div
                                 : _c == '=' ? Op::Equal
                                             : Op::Less;
                _x = Emit(_op, _level == 1 ? "bool" : "float", _x.reg, _y.reg);
            }
            return _x;
        }
        void Declare(FlintStd::string key, Text type)
        {
            auto _value = Expr(0);
            Check(_value.type == type && !m_vars.contains(key));
            m_vars.emplace(key, Emit(Op::Copy, type, _value.reg));
        }
        ui4 Position() const
        {
            return static_cast<ui4>(m_body.size());
        }
        void Block(int depth)
        {
            Check(depth < 48);
            auto _outer = m_vars;
            Need("{");
            while (!Take("}"))
            {
                if (Take("let"))
                {
                    FlintStd::string _name(Id());
                    Need(":");
                    auto _type = Id();
                    Need("=");
                    Check(!m_vars.contains(_name));
                    if (m_structs.contains(_type))
                    {
                        m_vars.emplace(_name, Value{ 0, _type });
                        Need(_type);
                        Need("(");
                        bool _first = true;
                        for (auto [_field, _kind] : m_structs.at(_type))
                        {
                            if (!_first)
                            {
                                Need(",");
                            }
                            _first = false;
                            Declare(_name + "." + FlintStd::string(_field), _kind);
                        }
                        Need(")");
                    }
                    else
                    {
                        Declare(_name, _type);
                    }
                    Need(";");
                    continue;
                }
                const bool _loop = Take("while");
                if (_loop || Take("if"))
                {
                    auto _start = Position();
                    Need("(");
                    auto _condition = Expr(0);
                    Need(")");
                    Check(_condition.type == "bool");
                    auto _branch = Position();
                    if (Position() > _start && m_body.back().op == Op::Less)
                    {
                        _branch--;
                        m_body.back().op = Op::BranchLessFalse;
                    }
                    else
                    {
                        m_body.push_back({ Op::Branch, 0, _condition.reg });
                    }
                    Block(depth + 1);
                    if (_loop)
                    {
                        m_body.push_back({ Op::Jump, 0, 0, 0, _start });
                    }
                    else if (Take("else"))
                    {
                        auto _end = Position();
                        m_body.push_back({ Op::Jump });
                        m_body[_branch].data = Position();
                        _branch = _end;
                        Block(depth + 1);
                    }
                    m_body[_branch].data = Position();
                    continue;
                }
                if (Take("return"))
                {
                    auto _result = Expr(0);
                    Check(_result.type == m_return);
                    m_body.push_back({ Op::Return, 0, _result.reg });
                    Need(";");
                    Need("}");
                    break;
                }
                const auto _key = Path(Id());
                if (m_fields.contains(_key))
                {
                    AssignField(m_fields.at(_key));
                    continue;
                }
                Check(m_vars.contains(_key));
                const auto _dst = m_vars.at(_key);
                Need("=");
                const auto _before = Position();
                auto _value = Expr(0);
                Check(_value.type == _dst.type && !m_structs.contains(_value.type));
                if (Position() > _before)
                {
                    m_body.back().dst = _dst.reg;
                }
                else
                {
                    m_body.push_back({ Op::Copy, _dst.reg, _value.reg });
                }
                Need(";");
            }
            m_vars = FlintStd::move(_outer);
        }

    public:
        explicit Compiler(Text source)
            : m_rest(source)
            , m_length(source.size())
        {
        }
        FlintStd::string Build()
        {
            constexpr auto _version = AssemblyVersion.LittleEndian();
            m_bytes.append(reinterpret_cast<const char*>(_version.data()), _version.size());
            const auto _importOffset = m_bytes.size();
            m_bytes.push_back(0);
            while (Take("import"))
            {
                auto _module = Id();
                Need(".");
                auto _name = Id();
                Need(";");
                Symbol(_name);
                Name(_module);
                Name(_name);
            }
            Check(m_symbols.size() < 256);
            m_bytes.ByteAt(_importOffset) = static_cast<UTF8Byte>(m_symbols.size());
            const auto _countOffset = m_bytes.size();
            m_bytes.push_back(0);
            FlintStd::set<Text> _components;
            while (Take("component"))
            {
                const auto _type = Id();
                const auto _alias = Id();
                Check(_components.insert(_type).second && _alias != "entity" && _alias != "input");
                const auto _bind = [&](Text key, Text kind)
                {
                    Check(m_components.size() < MaxBindings);
                    const auto _index = static_cast<si4>(m_components.size());
                    const auto _name = FlintStd::string(_alias) + "." + FlintStd::string(key);
                    const auto _output = key == "present" ? -1 : static_cast<si4>(EntityOutputs) + _index;
                    Check(m_components
                              .emplace(_name, SceneField{ "UpdateEntity", key, static_cast<si4>(EntityInputs) + _index,
                                                          _output, kind })
                              .second);
                    Name(_type);
                    Name(key);
                };
                _bind("present", "bool");
                Need("{");
                while (!Take("}"))
                {
                    const auto _key = Id();
                    Need(":");
                    Need("float");
                    Need(";");
                    _bind(_key, "float");
                }
            }
            m_bytes.ByteAt(_countOffset) = static_cast<UTF8Byte>(m_components.size());
            while (Take("enum"))
            {
                const auto _type = Id();
                Check(!IsScalar(_type));
                auto& _values = m_enums[_type];
                Need("{");
                do
                {
                    const auto _name = Id();
                    Check(_values.size() < 256 && _values.emplace(_name, static_cast<si4>(_values.size())).second);
                } while (Take(","));
                Need("}");
            }
            while (Take("struct"))
            {
                auto _type = Id();
                Check(!IsScalar(_type) && !m_structs.contains(_type));
                Need("{");
                FlintStd::set<Text> _names;
                while (!Take("}"))
                {
                    auto _field = Id();
                    Need(":");
                    auto _kind = Scalar();
                    Check(_names.insert(_field).second);
                    m_structs[_type].emplace_back(_field, _kind);
                    Need(";");
                }
                Check(!_names.empty());
            }
            do
            {
                Need("export");
                Need("fn");
                auto _name = Id();
                Name(_name);
                Need("(");
                auto _arg = Id();
                const Text _argType = Take(":") ? Scalar() : Text("float");
                Need(")");
                m_return = Take("->") ? Scalar() : Text("float");
                m_callback = _name;
                BindFields(_name);
                m_vars.clear();
                m_body.clear();
                m_constants.clear();
                m_next = 0;
                m_vars.emplace(FlintStd::string(_arg), Allocate(_argType));
                Block(0);
                for (auto& _i : m_body)
                {
                    if (_i.op == Op::Jump || _i.op == Op::Branch || _i.op == Op::BranchLessFalse)
                    {
                        Check(_i.data < m_body.size());
                        _i.data += static_cast<ui4>(m_constants.size());
                    }
                }
                m_body.insert(m_body.begin(), m_constants.begin(), m_constants.end());
                Check(!m_body.empty() && m_body.back().op == Op::Return && m_body.size() < 65536);
                Symbol(_name);
                m_signatures.emplace(_name, FlintStd::pair{ _argType, m_return });
                const auto _count = static_cast<ui2>(m_body.size());
                m_bytes.append(reinterpret_cast<const char*>(&_count), 2);
                m_bytes.append(reinterpret_cast<const char*>(m_body.data()), m_body.size() * sizeof(Instruction));
                for (const auto& _op : m_body)
                {
                    if (_op.op >= Op::Has && _op.op <= Op::SetProperty)
                    {
                        Name(m_names.at(_op.data));
                    }
                }
                m_names.clear();
                Skip();
            } while (!m_rest.empty());
            m_bytes.push_back(0);
            Check(m_bytes.size() <= MaxBytes);
            return m_bytes;
        }
    };
}
int main(int argc, char** argv)
{
    using namespace FlintEngine::Script;
    if (argc == 2 && FlintStd::string_view(argv[1]) == "--version")
    {
        FlintStd::cout << "FlintScript " << FlintEngine::ScriptVersion.ToString()
                  << " | Assembly " << FlintEngine::AssemblyVersion.ToString()
                  << " | Native ABI " << FlintEngine::NativeVersion.ToString() << '\n';
        return 0;
    }
    try
    {
        if (argc == 4 && FlintStd::string_view(argv[1]) == "pack")
        {
            Assembly::Package(argv[2], argv[3]);
            return 0;
        }
        if (argc == 4 && (FlintStd::string_view(argv[1]) == "native" || FlintStd::string_view(argv[1]) == "scene-native"))
        {
            EmitNative(Assembly::Load(argv[2]), argv[3], FlintStd::string_view(argv[1]) == "scene-native");
            return 0;
        }
        if (argc == 4 && FlintStd::string_view(argv[1]) == "build")
        {
            const FlintStd::filesystem::path _source(argv[2]);
            const FlintStd::filesystem::path _output(argv[3]);
            const auto _length = FlintStd::filesystem::file_size(_source);
            const bool _graph = _source.extension() == ".fgraph";
            const bool _emitSource = _graph && _output.extension() == ".fscript";
            if ((!_graph && _source.extension() != ".fscript") ||
                (!_emitSource && _output.extension() != ".fassembly") || _length > MaxBytes)
            {
                throw FlintStd::runtime_error(
                    "Expected .fscript or .fgraph -> .fassembly, or .fgraph -> .fscript (max 1 MiB)");
            }
            FlintStd::ifstream _input(_source, FlintStd::ios::binary);
            _input.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
            FlintStd::string _text(_length, ' ');
            _input.read(_text.Bytes(), _text.size());
            if (_graph)
            {
                _text = LowerGraph(_text);
            }
            auto _bytes = Compiler(_text).Build();
            if (_emitSource)
            {
                _bytes = FlintStd::move(_text);
            }
            FlintStd::ofstream _file(_output, FlintStd::ios::binary);
            _file.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
            _file.write(_bytes.Bytes(), _bytes.size());
            _file.close();
            return 0;
        }
        if (argc == 5 && (FlintStd::string_view(argv[1]) == "run" || FlintStd::string_view(argv[1]) == "jit"))
        {
            const auto _assembly = Assembly::Load(argv[2]);
            const FlintStd::string_view _arg(argv[4]);
            sf4 _value{};
            const auto _end = _arg.data() + _arg.size();
            const auto _result = ParseFloat(_arg.data(), _end, _value);
            if (_result.ec == FlintStd::errc{} && _result.ptr == _end)
            {
                if (FlintStd::string_view(argv[1]) == "jit")
                {
#ifdef FLINT_SCRIPT_JIT
                    FlintStd::cout << JitFunction(_assembly.Find(argv[3]))(_value) << FlintStd::endl;
                    return 0;
#else
                    throw FlintStd::runtime_error("Build with FLINT_SCRIPT_JIT=ON");
#endif
                }
                FlintStd::cout << Execute(_assembly.Find(argv[3]), _value) << '\n';
                return 0;
            }
        }
        throw FlintStd::runtime_error(
            "fscript build source.fscript|source.fgraph output.fassembly | native|scene-native file.fassembly output.cpp | "
            "run|jit file.fassembly name number | pack file.fassembly folder");
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << error.what() << '\n';
        return 1;
    }
}
