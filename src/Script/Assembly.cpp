#include "Assembly.h"
#include <bit>
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace FlintEngine::Script
{
    namespace
    {
        void Check(bool valid)
        {
            if (!valid)
            {
                throw std::runtime_error("Invalid FlintScript assembly or incompatible ABI");
            }
        }
        std::string Name(std::istream& file)
        {
            std::string _value(file.get(), ' ');
            file.read(_value.data(), _value.size());
            Check(!_value.empty() &&
                  _value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") ==
                      std::string::npos);
            return _value;
        }
    }
    sf4 Function::Invoke(const Function& code, sf4 argument, ui4& budget, ui4 depth)
    {
        if (depth > 64)
        {
            throw std::runtime_error("FlintScript call depth exceeded");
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
            case Op::Literal:
                _out = std::bit_cast<sf4>(_i.data);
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
            case Op::Sin:
                _out = std::sin(_a);
                break;
            case Op::Cos:
                _out = std::cos(_a);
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
                _out = Invoke(*code.m_calls[_i.data], _a, budget, depth + 1);
                break;
            case Op::Return:
                return _a;
            }
        }
        throw std::runtime_error("FlintScript instruction limit exceeded");
    }

    class Loader
    {
    public:
        Assembly Read(const std::filesystem::path& path)
        {
            if (auto _it = m_loaded.find(path); _it != m_loaded.end())
            {
                return _it->second;
            }
            if (m_active.size() >= 32 || !m_active.insert(path).second)
            {
                throw std::runtime_error("Circular or deep dependency");
            }
            std::ifstream _file(path, std::ios::binary | std::ios::ate);
            if (!_file)
            {
                throw std::runtime_error("Missing assembly: " + path.string());
            }
            const auto _length = _file.tellg();
            Check(_length > 0 && _length <= static_cast<std::streamoff>(MaxBytes));
            m_bytes += static_cast<size>(_length);
            Check(m_bytes <= 8 * MaxBytes && m_loaded.size() < 128);
            _file.seekg(0);
            _file.exceptions(std::ios::badbit | std::ios::failbit);
            char _header[5];
            _file.read(_header, 5);
            Check(std::string_view(_header, 5) == Header);
            Assembly _result;
            std::vector<std::shared_ptr<const Function>> _links;
            const int _imports = _file.get();
            for (int i = 0; i < _imports; ++i)
            {
                const auto _module = Name(_file);
                const auto _symbol = Name(_file);
                const auto _dependency = Read(path.parent_path() / (_module + ".fassembly"));
                auto _it = _dependency.m_exports.find(_symbol);
                if (_it == _dependency.m_exports.end())
                {
                    throw std::runtime_error("Missing import: " + _module + "." + _symbol);
                }
                _links.push_back(_it->second);
            }
            while (_file.peek() != 0)
            {
                const auto _name = Name(_file);
                ui2 _count{};
                _file.read(reinterpret_cast<char*>(&_count), 2);
                Check(_count && _links.size() < 256);
                auto _fn = std::shared_ptr<Function>(new Function());
                _fn->m_body.resize(_count);
                _file.read(reinterpret_cast<char*>(_fn->m_body.data()), sizeof(Instruction) * _count);
                Check(_fn->m_body.back().op == Op::Return);
                for (auto& _i : _fn->m_body)
                {
                    Check(_i.op <= Op::Return);
                    if (_i.op == Op::Jump || _i.op == Op::Branch || _i.op == Op::BranchLessFalse)
                    {
                        Check(_i.data < _count);
                    }
                    if (_i.op == Op::Literal)
                    {
                        Check(std::isfinite(std::bit_cast<sf4>(_i.data)));
                    }
                    if (_i.op == Op::Call)
                    {
                        Check(_i.data < _links.size());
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
        std::map<std::filesystem::path, Assembly> m_loaded;
        std::set<std::filesystem::path> m_active;
    };

    Assembly Assembly::Load(const std::filesystem::path& path)
    {
        return Loader{}.Read(path);
    }
    const Function& Assembly::Find(std::string_view name) const
    {
        auto _it = m_exports.find(name);
        if (_it == m_exports.end())
        {
            throw std::runtime_error("Missing FlintScript export");
        }
        return *_it->second;
    }
    sf4 Execute(const Function& code, sf4 argument)
    {
        ui4 _budget = InstructionLimit;
        return Function::Invoke(code, argument, _budget, 0);
    }
}
