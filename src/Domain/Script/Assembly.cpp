#include "Assembly.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include <bit>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Script
{
    void ContextSize::Check(const Context& context) const
    {
        if (inputs > context.inputs.size() || outputs > context.outputs.size() || keys > context.keys.size())
        {
            throw FlintStd::runtime_error("Insufficient FlintScript context");
        }
    }

    void ContextSize::Include(const ContextSize& other)
    {
        inputs = FlintStd::max(inputs, other.inputs);
        outputs = FlintStd::max(outputs, other.outputs);
        keys = FlintStd::max(keys, other.keys);
        named = named || other.named;
    }

    sf4 Context::Named(Op op, UTF8StringView name, sf4 value) const
    {
        if (entity.empty())
        {
            throw FlintStd::runtime_error("Missing entity context");
        }
        if (op == Op::Property || op == Op::SetProperty)
        {
            const auto _dot = name.find('.');
            if (_dot != UTF8StringView::NPOS)
            {
                for (auto& _field : fields)
                {
                    if (_field.type == name.substr(0, _dot) && _field.key == name.substr(_dot + 1))
                    {
                        if (op == Op::SetProperty)
                        {
                            if (!FlintStd::isfinite(value))
                            {
                                throw FlintStd::runtime_error("Invalid component value");
                            }
                            _field.value = value;
                        }
                        return _field.value;
                    }
                }
            }
            throw FlintStd::runtime_error(("Missing component property: " + UTF8String(name)).c_str());
        }
        return static_cast<sf4>(op == Op::Entity ? entity == name
                                                 : FlintStd::ranges::find(components, name) != components.end());
    }

    sf4 Context::Apply(Op op, sf4 index, sf4 value) const
    {
        const auto _limit = op == Op::Held ? keys.size() : op == Op::Write ? outputs.size() : inputs.size();
        if (!FlintStd::isfinite(index) || index < 0 || index >= static_cast<sf4>(_limit) || index != FlintStd::floor(index))
        {
            throw FlintStd::runtime_error("Invalid script context index");
        }
        const auto _i = static_cast<size>(index);
        if (op == Op::Write)
        {
            if (!FlintStd::isfinite(value))
            {
                throw FlintStd::runtime_error("Invalid script output");
            }
            return outputs[_i] = value;
        }
        return op == Op::Held ? static_cast<sf4>(keys[_i] != 0) : inputs[_i];
    }

    sf4 Function::Invoke(const Function& code, sf4 argument, ui4& budget, ui4 depth, Context context)
    {
        if (depth > 64)
        {
            throw FlintStd::runtime_error("FlintScript call depth exceeded");
        }
        sf4 _r[256]{};
        _r[0] = argument;
        size _pc = 0;
        while (budget)
        {
            --budget;
            const auto& _i = code.m_body[_pc++];
            auto& _out = _r[_i.dst];
            const auto _a = _r[_i.a];
            const auto _b = _r[_i.b];
            switch (_i.op)
            {
            case Op::LoadInput:
                _out = context.inputs[_i.data];
                break;
            case Op::StoreOutput:
                if (!FlintStd::isfinite(_a))
                {
                    throw FlintStd::runtime_error("Invalid script output");
                }
                context.outputs[_i.data] = _a;
                break;
            case Op::LoadKey:
                _out = static_cast<sf4>(context.keys[_i.data] != 0);
                break;
            case Op::Literal:
                _out = FlintStd::bit_cast<sf4>(_i.data);
                break;
            case Op::Copy:
                _out = _a;
                break;
            case Op::Add:
                _out = _a + _b;
                break;
            case Op::Sub:
                _out = _a - _b;
                break;
            case Op::Mul:
                _out = _a * _b;
                break;
            case Op::Div:
                _out = _a / _b;
                break;
            case Op::Neg:
                _out = -_a;
                break;
            case Op::Has:
            case Op::Entity:
            case Op::Property:
            case Op::SetProperty:
                _out = context.Named(_i.op, code.m_names[_i.data], _a);
                break;
            case Op::Mod:
                _out = FlintStd::fmod(_a, _b);
                break;
            case Op::Read:
            case Op::Write:
            case Op::Held:
                _out = context.Apply(_i.op, _a, _b);
                break;
            case Op::Sin:
                _out = FlintStd::sin(_a);
                break;
            case Op::Cos:
                _out = FlintStd::cos(_a);
                break;
            case Op::Less:
                _out = _a < _b;
                break;
            case Op::Equal:
                _out = _a == _b;
                break;
            case Op::BranchLessFalse:
                if (!(_a < _b))
                {
                    _pc = _i.data;
                }
                break;
            case Op::Branch:
                if (!_a)
                {
                    _pc = _i.data;
                }
                break;
            case Op::Jump:
                _pc = _i.data;
                break;
            case Op::Call:
                _out = Invoke(*code.m_calls[_i.data], _a, budget, depth + 1, context);
                break;
            case Op::Return:
                return _a;
            }
        }
        throw FlintStd::runtime_error("FlintScript instruction limit exceeded");
    }

    const Function* Assembly::Lookup(UTF8StringView name) const
    {
        const auto _it = m_exports.find(name);
        return _it == m_exports.end() ? nullptr : _it->second.get();
    }

    const Function& Assembly::Find(UTF8StringView name) const
    {
        auto _it = m_exports.find(name);
        if (_it == m_exports.end())
        {
            throw FlintStd::runtime_error("Missing FlintScript export");
        }
        return *_it->second;
    }
    sf4 Execute(const Function& code, sf4 argument, Context context)
    {
        code.Required().Check(context);
        ui4 _budget = INSTRUCTION_LIMIT;
        if (code.m_native)
        {
            return code.m_native(argument, context, _budget, 0);
        }
        return Function::Invoke(code, argument, _budget, 0, context);
    }
}
