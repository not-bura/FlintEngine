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

    sf4 Context::Named(Operator code, UTF8StringView name, sf4 value) const
    {
        if (entity.empty())
        {
            throw FlintStd::runtime_error("Missing entity context");
        }
        if (code == Operator::Property || code == Operator::SetProperty)
        {
            const auto _dot = name.find('.');
            if (_dot != UTF8StringView::NPOS)
            {
                for (auto& _field : fields)
                {
                    if (_field.type == name.substr(0, _dot) && _field.key == name.substr(_dot + 1))
                    {
                        if (code == Operator::SetProperty)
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
        return static_cast<sf4>(code == Operator::Entity ? entity == name
                                                 : FlintStd::ranges::find(components, name) != components.end());
    }

    sf4 Context::Apply(Operator code, sf4 index, sf4 value) const
    {
        const auto _limit = code == Operator::Held ? keys.size() : code == Operator::Write ? outputs.size() : inputs.size();
        if (!FlintStd::isfinite(index) || index < 0 || index >= static_cast<sf4>(_limit) || index != FlintStd::floor(index))
        {
            throw FlintStd::runtime_error("Invalid script context index");
        }
        const auto _i = static_cast<size>(index);
        if (code == Operator::Write)
        {
            if (!FlintStd::isfinite(value))
            {
                throw FlintStd::runtime_error("Invalid script output");
            }
            return outputs[_i] = value;
        }
        return code == Operator::Held ? static_cast<sf4>(keys[_i] != 0) : inputs[_i];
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
            switch (_i.code)
            {
            case Operator::LoadInput:
                _out = context.inputs[_i.data];
                break;
            case Operator::StoreOutput:
                if (!FlintStd::isfinite(_a))
                {
                    throw FlintStd::runtime_error("Invalid script output");
                }
                context.outputs[_i.data] = _a;
                break;
            case Operator::LoadKey:
                _out = static_cast<sf4>(context.keys[_i.data] != 0);
                break;
            case Operator::Literal:
                _out = FlintStd::bit_cast<sf4>(_i.data);
                break;
            case Operator::Copy:
                _out = _a;
                break;
            case Operator::Add:
                _out = _a + _b;
                break;
            case Operator::Sub:
                _out = _a - _b;
                break;
            case Operator::Mul:
                _out = _a * _b;
                break;
            case Operator::Div:
                _out = _a / _b;
                break;
            case Operator::Neg:
                _out = -_a;
                break;
            case Operator::Has:
            case Operator::Entity:
            case Operator::Property:
            case Operator::SetProperty:
                _out = context.Named(_i.code, code.m_names[_i.data], _a);
                break;
            case Operator::Mod:
                _out = FlintStd::fmod(_a, _b);
                break;
            case Operator::Read:
            case Operator::Write:
            case Operator::Held:
                _out = context.Apply(_i.code, _a, _b);
                break;
            case Operator::Sin:
                _out = FlintStd::sin(_a);
                break;
            case Operator::Cos:
                _out = FlintStd::cos(_a);
                break;
            case Operator::Less:
                _out = _a < _b;
                break;
            case Operator::Equal:
                _out = _a == _b;
                break;
            case Operator::BranchLessFalse:
                if (!(_a < _b))
                {
                    _pc = _i.data;
                }
                break;
            case Operator::Branch:
                if (!_a)
                {
                    _pc = _i.data;
                }
                break;
            case Operator::Jump:
                _pc = _i.data;
                break;
            case Operator::Call:
                _out = Invoke(*code.m_calls[_i.data], _a, budget, depth + 1, context);
                break;
            case Operator::Return:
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
