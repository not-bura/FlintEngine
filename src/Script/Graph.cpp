#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Graph.h"
#include "Domain/Type.h"
#include "ParseFloat.h"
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
            FlintStd::string op;
            FlintEngine::List<FlintStd::string> inputs;
            bool visiting{};
            FlintStd::string variable;
        };
        void Require(bool valid, const FlintStd::string& id)
        {
            if (!valid)
            {
                throw FlintStd::runtime_error(("Invalid graph node or connection: " + id).c_str());
            }
        }
        class Graph
        {
        public:
            FlintStd::string Lower(FlintStd::string_view graph)
            {
                FlintStd::istringstream _input{ FlintStd::NativeString(graph) };
                FlintStd::string _line;
                FlintStd::string _name;
                FlintStd::string _root;
                while (FlintStd::getline(_input, _line))
                {
                    FlintStd::istringstream _row(FlintStd::NativeString(_line));
                    FlintStd::string _id;
                    if (!(_row >> _id))
                    {
                        continue;
                    }
                    FlintStd::string _token;
                    if (_id == "export")
                    {
                        Require(_name.empty() && (_row >> _name >> _root) && !(_row >> _token), _id);
                        Require(_name.find_first_not_of(
                                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") ==
                                    FlintStd::string::npos,
                                _name);
                        continue;
                    }
                    Node _node;
                    Require((_row >> _node.op) && m_nodes.size() < 128, _id);
                    while (_row >> _token)
                    {
                        _node.inputs.push_back(_token);
                    }
                    Require(m_nodes.emplace(_id, FlintStd::move(_node)).second, _id);
                }
                Require(!_root.empty(), "export");
                m_code = "export fn " + _name + "(x: float) -> float {\n";
                const auto _result = Visit(_root);
                Require(m_count == m_nodes.size(), "unreachable node");
                return m_code + "    return " + _result + ";\n}\n";
            }

        private:
            FlintStd::map<FlintStd::string, Node> m_nodes;
            FlintStd::string m_code;
            size m_count{};

            FlintStd::string Visit(const FlintStd::string& id)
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
                FlintStd::string _expr;
                if (_op == "input")
                {
                    _arity(0);
                    _expr = "x";
                }
                else if (_op == "constant")
                {
                    _arity(1);
                    sf4 _value{};
                    const auto _begin = _pins[0].Bytes();
                    const auto _end = _begin + _pins[0].size();
                    const auto _parse = ParseFloat(_begin, _end, _value);
                    Require(_parse.ec == FlintStd::errc{} && _parse.ptr == _end && FlintStd::isfinite(_value), id);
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
                    const auto _temp = "choice" + FlintStd::to_string(m_count);
                    m_code += "    let " + _temp + ": float = " + _no + ";\n    if (" + _condition + ") { " + _temp +
                              " = " + _yes + "; }\n";
                    _expr = _temp;
                }
                else
                {
                    static const FlintStd::map<FlintStd::string, FlintStd::string> _operators{
                        { "add", "+" }, { "sub", "-" }, { "mul", "*" }, { "div", "/" }, { "less", "<" }
                    };
                    Require(_operators.contains(_op), id);
                    _arity(2);
                    const auto _lhs = Visit(_pins[0]);
                    const auto _rhs = Visit(_pins[1]);
                    _expr = _lhs + " " + _operators.at(_op) + " " + _rhs;
                }
                _node.variable = "v" + FlintStd::to_string(m_count++);
                m_code += "    let " + _node.variable + (_op == "less" ? ": bool = " : ": float = ") + _expr + ";\n";
                _node.visiting = false;
                return _node.variable;
            }
        };
    }

    FlintStd::string LowerGraph(FlintStd::string_view graph)
    {
        return Graph{}.Lower(graph);
    }
}
