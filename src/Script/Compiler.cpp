#include "Assembly.h"
#include "Jit.h"
#include "Graph.h"
#include <bit>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

namespace FlintEngine::Script
{
    class Compiler
    {
        using Text = std::string_view;
        struct Value
        {
            ui1 reg;
            Text type;
        };
        using Fields = std::vector<std::pair<Text, Text>>;
        Text m_rest;
        size m_length;
        std::string m_bytes{ Header };
        std::map<Text, Fields> m_structs;
        std::map<Text, ui4> m_symbols;
        std::map<std::string, Value> m_vars;
        std::vector<Instruction> m_body;
        std::vector<Instruction> m_constants;
        ui4 m_next{};
        void Check(bool valid) const
        {
            if (!valid)
            {
                throw std::runtime_error("Syntax, type or limit error at byte " +
                                         std::to_string(m_length - m_rest.size()));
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
            if (Letter(token.front()) && m_rest.size() > token.size() &&
                (Letter(m_rest[token.size()]) || Digit(m_rest[token.size()])))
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
            Check(!m_rest.empty() && Letter(m_rest.front()));
            size _n = 1;
            while (_n < m_rest.size() && (Letter(m_rest[_n]) || Digit(m_rest[_n])))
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
            m_bytes.push_back(static_cast<char>(name.size()));
            m_bytes.append(name);
        }
        void Symbol(Text name)
        {
            Check(m_symbols.size() < 256 && name != "sin" && name != "cos" &&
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
        Value Variable(Text name)
        {
            std::string _key(name);
            if (Take("."))
            {
                _key += ".";
                _key += Id();
            }
            Check(m_vars.contains(_key));
            return m_vars.at(_key);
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
                return Emit(Op::Literal, "bool", 0, 0, std::bit_cast<ui4>(1.f));
            }
            if (Take("false"))
            {
                return Emit(Op::Literal, "bool");
            }
            Check(!m_rest.empty());
            if (Digit(m_rest.front()) || m_rest.front() == '.')
            {
                sf4 _x{};
                auto _result = std::from_chars(m_rest.data(), m_rest.data() + m_rest.size(), _x);
                Check(_result.ec == std::errc{} && std::isfinite(_x));
                m_rest.remove_prefix(_result.ptr - m_rest.data());
                return Emit(Op::Literal, "float", 0, 0, std::bit_cast<ui4>(_x));
            }
            auto _name = Id();
            if (!Take("("))
            {
                return Variable(_name);
            }
            auto _x = Expr(depth + 1);
            Need(")");
            Check(_x.type == "float");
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
                const auto _c = m_rest.front();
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
                    std::swap(_x, _y);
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
        void Declare(std::string key, Text type)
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
                    std::string _name(Id());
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
                            Declare(_name + "." + std::string(_field), _kind);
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
                    Check(_result.type == "float");
                    m_body.push_back({ Op::Return, 0, _result.reg });
                    Need(";");
                    Need("}");
                    break;
                }
                const auto _dst = Variable(Id());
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
            m_vars = std::move(_outer);
        }

    public:
        explicit Compiler(Text source)
            : m_rest(source)
            , m_length(source.size())
        {
        }
        std::string Build()
        {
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
            m_bytes[5] = static_cast<char>(m_symbols.size());
            while (Take("struct"))
            {
                auto _type = Id();
                Check(_type != "bool" && _type != "float" && !m_structs.contains(_type));
                Need("{");
                std::set<Text> _names;
                while (!Take("}"))
                {
                    auto _field = Id();
                    Need(":");
                    auto _kind = Id();
                    Check((_kind == "float" || _kind == "bool") && _names.insert(_field).second);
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
                if (Take(":"))
                {
                    Need("float");
                }
                Need(")");
                if (Take("->"))
                {
                    Need("float");
                }
                m_vars.clear();
                m_body.clear();
                m_constants.clear();
                m_next = 0;
                m_vars.emplace(std::string(_arg), Allocate("float"));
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
                const auto _count = static_cast<ui2>(m_body.size());
                m_bytes.append(reinterpret_cast<const char*>(&_count), 2);
                m_bytes.append(reinterpret_cast<const char*>(m_body.data()), m_body.size() * sizeof(Instruction));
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
    try
    {
        if (argc == 4 && std::string_view(argv[1]) == "native")
        {
            EmitNative(Assembly::Load(argv[2]), argv[3]);
            return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "build")
        {
            const std::filesystem::path _source(argv[2]);
            const std::filesystem::path _output(argv[3]);
            const auto _length = std::filesystem::file_size(_source);
            const bool _graph = _source.extension() == ".fgraph";
            const bool _emitSource = _graph && _output.extension() == ".fscript";
            if ((!_graph && _source.extension() != ".fscript") ||
                (!_emitSource && _output.extension() != ".fassembly") || _length > MaxBytes)
            {
                throw std::runtime_error(
                    "Expected .fscript or .fgraph -> .fassembly, or .fgraph -> .fscript (max 1 MiB)");
            }
            std::ifstream _input(_source, std::ios::binary);
            _input.exceptions(std::ios::badbit | std::ios::failbit);
            std::string _text(_length, ' ');
            _input.read(_text.data(), _text.size());
            if (_graph)
            {
                _text = LowerGraph(_text);
            }
            auto _bytes = Compiler(_text).Build();
            if (_emitSource)
            {
                _bytes = std::move(_text);
            }
            std::ofstream _file(_output, std::ios::binary);
            _file.exceptions(std::ios::badbit | std::ios::failbit);
            _file.write(_bytes.data(), _bytes.size());
            _file.close();
            return 0;
        }
        if (argc == 5 && (std::string_view(argv[1]) == "run" || std::string_view(argv[1]) == "jit"))
        {
            const auto _assembly = Assembly::Load(argv[2]);
            const std::string_view _arg(argv[4]);
            sf4 _value{};
            const auto _end = _arg.data() + _arg.size();
            const auto _result = std::from_chars(_arg.data(), _end, _value);
            if (_result.ec == std::errc{} && _result.ptr == _end)
            {
                if (std::string_view(argv[1]) == "jit")
                {
#ifdef FLINT_SCRIPT_JIT
                    std::cout << JitFunction(_assembly.Find(argv[3]))(_value) << std::endl;
                    return 0;
#else
                    throw std::runtime_error("Build with FLINT_SCRIPT_JIT=ON");
#endif
                }
                std::cout << Execute(_assembly.Find(argv[3]), _value) << '\n';
                return 0;
            }
        }
        throw std::runtime_error(
            "fscript build source.fscript|source.fgraph output.fassembly | native file.fassembly output.cpp | "
            "run|jit file.fassembly name number");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
