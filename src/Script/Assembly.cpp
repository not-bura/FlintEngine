#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Assembly.h"
#include <bit>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Script
{
    namespace
    {
        void Check(bool valid)
        {
            if (!valid)
            {
                throw FlintStd::runtime_error("Invalid FlintScript assembly or incompatible ABI");
            }
        }
        FlintStd::string Name(FlintStd::istream& file)
        {
            FlintStd::string _value(file.get(), ' ');
            file.read(_value.Bytes(), _value.size());
            Check(!_value.empty() &&
                  _value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") ==
                      FlintStd::string::npos);
            return _value;
        }
    }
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

    sf4 Context::Named(Op op, FlintStd::string_view name, sf4 value) const
    {
        if (entity.empty())
        {
            throw FlintStd::runtime_error("Missing entity context");
        }
        if (op == Op::Property || op == Op::SetProperty)
        {
            const auto _dot = name.find('.');
            if (_dot != FlintStd::string_view::npos)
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
            throw FlintStd::runtime_error(("Missing component property: " + FlintStd::string(name)).c_str());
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

    class Loader
    {
    public:
        void Package(const FlintStd::filesystem::path& destination) const
        {
            FlintStd::filesystem::create_directories(destination);
            for (const auto& [_path, _assembly] : m_loaded)
            {
                FlintStd::filesystem::copy_file(_path, destination / _path.filename(),
                                           FlintStd::filesystem::copy_options::overwrite_existing);
            }
        }
        Assembly Read(const FlintStd::filesystem::path& path)
        {
            if (auto _it = m_loaded.find(path); _it != m_loaded.end())
            {
                return _it->second;
            }
            if (m_active.size() >= 32 || !m_active.insert(path).second)
            {
                throw FlintStd::runtime_error("Circular or deep dependency");
            }
            FlintStd::ifstream _file(path, FlintStd::ios::binary | FlintStd::ios::ate);
            if (!_file)
            {
                throw FlintStd::runtime_error("Missing assembly: " + path.string());
            }
            return Decode(_file, path);
        }

        Assembly Decode(FlintStd::istream& _file, const FlintStd::filesystem::path& path)
        {
            const auto _length = _file.tellg();
            Check(_length > 0 && _length <= static_cast<FlintStd::streamoff>(MaxBytes));
            m_bytes += static_cast<size>(_length);
            Check(m_bytes <= 8 * MaxBytes && m_loaded.size() < 128);
            _file.seekg(0);
            _file.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
            Version::Bytes _header{};
            Check(_length >= static_cast<FlintStd::streamoff>(_header.size()));
            _file.read(reinterpret_cast<char*>(_header.data()), _header.size());
            const auto _version = Version::FromLittleEndian(_header);
            if (_version != AssemblyVersion)
            {
                throw FlintStd::runtime_error(("Unsupported FlintScript assembly " + _version.ToString() +
                                         ", expected " + AssemblyVersion.ToString()).c_str());
            }
            Assembly _result;
            FlintEngine::List<FlintStd::shared_ptr<const Function>> _links;
            const int _imports = _file.get();
            Check(!path.empty() || _imports == 0);
            for (int i = 0; i < _imports; ++i)
            {
                const auto _module = Name(_file);
                const auto _symbol = Name(_file);
                const auto _dependency = Read(path.parent_path() / (_module + ".fassembly").c_str());
                auto _it = _dependency.m_exports.find(_symbol);
                if (_it == _dependency.m_exports.end())
                {
                    throw FlintStd::runtime_error(("Missing import: " + _module + "." + _symbol).c_str());
                }
                _links.push_back(_it->second);
            }
            const int _bindings = _file.get();
            Check(_bindings >= 0 && _bindings <= static_cast<int>(MaxBindings));
            for (int i = 0; i < _bindings; ++i)
            {
                auto _type = Name(_file);
                auto _key = Name(_file);
                _result.m_bindings.push_back({ FlintStd::move(_type), FlintStd::move(_key) });
            }
            while (_file.peek() != 0)
            {
                const auto _name = Name(_file);
                ui2 _count{};
                _file.read(reinterpret_cast<char*>(&_count), 2);
                Check(_count && _links.size() < 256);
                auto _fn = FlintStd::shared_ptr<Function>(new Function());
                _fn->m_body.resize(_count);
                _file.read(reinterpret_cast<char*>(_fn->m_body.data()), sizeof(Instruction) * _count);
                Check(_fn->m_body.back().op == Op::Return);
                for (auto& _i : _fn->m_body)
                {
                    Check(_i.op <= Op::LoadKey);
                    if (_i.op >= Op::LoadInput)
                    {
                        Check(_i.data < 256);
                        const auto _count = _i.data + 1;
                        _fn->m_required.Include({ _i.op == Op::LoadInput ? _count : 0,
                                                  _i.op == Op::StoreOutput ? _count : 0,
                                                  _i.op == Op::LoadKey ? _count : 0 });
                    }
                    else if (_i.op >= Op::Has)
                    {
                        _fn->m_required.named = true;
                        const auto _length = _file.get();
                        Check(_length > 0 && _length <= 128);
                        auto& _text = _fn->m_names.emplace_back(_length, ' ');
                        _file.read(_text.Bytes(), _length);
                        _i.data = static_cast<ui4>(_fn->m_names.size() - 1);
                    }
                    if (_i.op == Op::Jump || _i.op == Op::Branch || _i.op == Op::BranchLessFalse)
                    {
                        Check(_i.data < _count);
                    }
                    if (_i.op == Op::Literal)
                    {
                        Check(FlintStd::isfinite(FlintStd::bit_cast<sf4>(_i.data)));
                    }
                    if (_i.op == Op::Call)
                    {
                        Check(_i.data < _links.size());
                        _fn->m_required.Include(_links[_i.data]->Required());
                        _fn->m_calls.push_back(_links[_i.data]);
                        _i.data = static_cast<ui4>(_fn->m_calls.size() - 1);
                    }
                }
                Check(_result.m_exports.emplace(_name, _fn).second);
                _links.push_back(_fn);
            }
            _file.get();
            Check(_file.tellg() == _length && !_result.m_exports.empty());
            m_active.erase(path);
            m_loaded.emplace(path, _result);
            return _result;
        }

    private:
        size m_bytes{};
        FlintStd::map<FlintStd::filesystem::path, Assembly> m_loaded;
        FlintStd::set<FlintStd::filesystem::path> m_active;
    };

    void Assembly::Package(const FlintStd::filesystem::path& path, const FlintStd::filesystem::path& destination)
    {
        if (path.extension() != ".fassembly")
        {
            throw FlintStd::runtime_error("Expected .fassembly input");
        }
        Loader _loader;
        _loader.Read(path);
        _loader.Package(destination);
    }

    Assembly Assembly::FromBytes(FlintStd::string bytes)
    {
        FlintStd::istringstream _stream(FlintStd::NativeString(bytes), FlintStd::ios::binary);
        _stream.seekg(0, FlintStd::ios::end);
        return Loader{}.Decode(_stream, {});
    }

    Assembly Assembly::Load(const FlintStd::filesystem::path& path)
    {
        return Loader{}.Read(path);
    }
    const Function* Assembly::Lookup(FlintStd::string_view name) const
    {
        const auto _it = m_exports.find(name);
        return _it == m_exports.end() ? nullptr : _it->second.get();
    }

    const Function& Assembly::Find(FlintStd::string_view name) const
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
        ui4 _budget = InstructionLimit;
        if (code.m_native)
        {
            return code.m_native(argument, context, _budget, 0);
        }
        return Function::Invoke(code, argument, _budget, 0, context);
    }
}
