#include "Graph.h"
#include "Domain/Type.h"
#include <charconv>
#include <cmath>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace FlintEngine::Script
{
    namespace
    {
        struct Node
        {
            std::string op;
            std::vector<std::string> inputs;
            bool visiting{};
            std::string variable;
        };
        void Require(bool valid, const std::string& id)
        {
            if (!valid)
            {
                throw std::runtime_error("Invalid graph node or connection: " + id);
            }
        }
        class Graph
        {
        public:
            std::string Lower(std::string_view graph)
            {
                std::istringstream _input{ std::string(graph) };
                std::string _line;
                std::string _name;
                std::string _root;
                while (std::getline(_input, _line))
                {
                    std::istringstream _row(_line);
                    std::string _id;
                    if (!(_row >> _id))
                    {
                        continue;
                    }
                    std::string _token;
                    if (_id == "export")
                    {
                        Require(_name.empty() && (_row >> _name >> _root) && !(_row >> _token), _id);
                        Require(_name.find_first_not_of(
                                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") ==
                                    std::string::npos,
                                _name);
                        continue;
                    }
                    Node _node;
                    Require((_row >> _node.op) && m_nodes.size() < 128, _id);
                    while (_row >> _token)
                    {
                        _node.inputs.push_back(_token);
                    }
                    Require(m_nodes.emplace(_id, std::move(_node)).second, _id);
                }
                Require(!_root.empty(), "export");
                m_code = "export fn " + _name + "(x: float) -> float {\n";
                const auto _result = Visit(_root);
                Require(m_count == m_nodes.size(), "unreachable node");
                return m_code + "    return " + _result + ";\n}\n";
            }

        private:
            std::map<std::string, Node> m_nodes;
            std::string m_code;
            size m_count{};

            std::string Visit(const std::string& id)
            {
                Require(m_nodes.contains(id), id);
                auto& _node = m_nodes.at(id);
                Require(!_node.visiting, id);
                if (!_node.variable.empty())
                {
                    return _node.variable;
                }
                _node.visiting = true;
                const auto& _op = _node.op;
                const auto& _pins = _node.inputs;
                const auto _arity = [&](size count) { Require(_pins.size() == count, id); };
                std::string _expr;
                if (_op == "input")
                {
                    _arity(0);
                    _expr = "x";
                }
                else if (_op == "constant")
                {
                    _arity(1);
                    sf4 _value{};
                    const auto _begin = _pins[0].data();
                    const auto _end = _begin + _pins[0].size();
                    const auto _parse = std::from_chars(_begin, _end, _value);
                    Require(_parse.ec == std::errc{} && _parse.ptr == _end && std::isfinite(_value), id);
                    _expr = _pins[0];
                }
                else if (_op == "sin" || _op == "cos")
                {
                    _arity(1);
                    _expr = _op + "(" + Visit(_pins[0]) + ")";
                }
                else if (_op == "select")
                {
                    _arity(3);
                    const auto _condition = Visit(_pins[0]);
                    const auto _yes = Visit(_pins[1]);
                    const auto _no = Visit(_pins[2]);
                    const auto _temp = "choice" + std::to_string(m_count);
                    m_code += "    let " + _temp + ": float = " + _no + ";\n    if (" + _condition + ") { " + _temp +
                              " = " + _yes + "; }\n";
                    _expr = _temp;
                }
                else
                {
                    static const std::map<std::string, std::string> _operators{
                        { "add", "+" }, { "sub", "-" }, { "mul", "*" }, { "div", "/" }, { "less", "<" }
                    };
                    Require(_operators.contains(_op), id);
                    _arity(2);
                    const auto _lhs = Visit(_pins[0]);
                    const auto _rhs = Visit(_pins[1]);
                    _expr = _lhs + " " + _operators.at(_op) + " " + _rhs;
                }
                _node.variable = "v" + std::to_string(m_count++);
                m_code += "    let " + _node.variable + (_op == "less" ? ": bool = " : ": float = ") + _expr + ";\n";
                _node.visiting = false;
                return _node.variable;
            }
        };
    }

    std::string LowerGraph(std::string_view graph)
    {
        return Graph{}.Lower(graph);
    }
}
