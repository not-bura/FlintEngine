#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Domain/Script/Assembly.h"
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
        UTF8String Name(FlintStd::istream& file)
        {
            UTF8String _value(file.get(), ' ');
            file.read(_value.Bytes(), _value.size());
            Check(!_value.empty() &&
                  _value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") ==
                      UTF8String::NPOS);
            return _value;
        }
    }
    class Loader
    {
    public:
        void Package(const std::filesystem::path& destination) const
        {
            FlintStd::filesystem::create_directories(destination);
            for (const auto& [_path, _assembly] : m_loaded)
            {
                FlintStd::filesystem::copy_file(_path, destination / _path.filename(),
                                           FlintStd::filesystem::copy_options::overwrite_existing);
            }
        }
        Assembly Read(const std::filesystem::path& path)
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

        Assembly Decode(FlintStd::istream& _file, const std::filesystem::path& path)
        {
            const auto _length = _file.tellg();
            Check(_length > 0 && _length <= static_cast<FlintStd::streamoff>(MAX_BYTES));
            m_bytes += static_cast<size>(_length);
            Check(m_bytes <= 8 * MAX_BYTES && m_loaded.size() < 128);
            _file.seekg(0);
            _file.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
            Version::Bytes _header{};
            Check(_length >= static_cast<FlintStd::streamoff>(_header.size()));
            _file.read(reinterpret_cast<char*>(_header.data()), _header.size());
            const auto _version = Version::FromLittleEndian(_header);
            if (_version != ASSEMBLY_VERSION)
            {
                throw FlintStd::runtime_error(("Unsupported FlintScript assembly " + _version.ToString() +
                                         ", expected " + ASSEMBLY_VERSION.ToString()).c_str());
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
            Check(_bindings >= 0 && _bindings <= static_cast<int>(MAX_BINDINGS));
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
                Check(_fn->m_body.back().code == Operator::Return);
                for (auto& _i : _fn->m_body)
                {
                    Check(_i.code <= Operator::LoadKey);
                    if (_i.code >= Operator::LoadInput)
                    {
                        Check(_i.data < 256);
                        const auto _count = _i.data + 1;
                        _fn->m_required.Include({ _i.code == Operator::LoadInput ? _count : 0,
                                                  _i.code == Operator::StoreOutput ? _count : 0,
                                                  _i.code == Operator::LoadKey ? _count : 0 });
                    }
                    else if (_i.code >= Operator::Has)
                    {
                        _fn->m_required.named = true;
                        const auto _length = _file.get();
                        Check(_length > 0 && _length <= 128);
                        auto& _text = _fn->m_names.emplace_back(_length, ' ');
                        _file.read(_text.Bytes(), _length);
                        _i.data = static_cast<ui4>(_fn->m_names.size() - 1);
                    }
                    if (_i.code == Operator::Jump || _i.code == Operator::Branch || _i.code == Operator::BranchLessFalse)
                    {
                        Check(_i.data < _count);
                    }
                    if (_i.code == Operator::Literal)
                    {
                        Check(FlintStd::isfinite(FlintStd::bit_cast<sf4>(_i.data)));
                    }
                    if (_i.code == Operator::Call)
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
        size m_bytes = 0;
        FlintStd::map<std::filesystem::path, Assembly> m_loaded;
        FlintStd::set<std::filesystem::path> m_active;
    };

    void Assembly::Package(const Path& path, const Path& destination)
    {
        if (path.Native().extension() != ".fassembly")
        {
            throw FlintStd::runtime_error("Expected .fassembly input");
        }
        Loader _loader;
        _loader.Read(path.Native());
        _loader.Package(destination.Native());
    }

    Assembly Assembly::FromBytes(UTF8String bytes)
    {
        FlintStd::istringstream _stream(FlintStd::NativeString(bytes), FlintStd::ios::binary);
        _stream.seekg(0, FlintStd::ios::end);
        return Loader{}.Decode(_stream, {});
    }

    Assembly Assembly::Load(const Path& path)
    {
        return Loader{}.Read(path.Native());
    }
}
