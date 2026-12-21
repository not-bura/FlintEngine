#include "SceneProgram.h"
#include "Script/Jit.h"
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Runtime
{
    namespace
    {
        sf4 Checked(sf4 value)
        {
            if (!std::isfinite(value))
            {
                throw std::runtime_error("Non-finite scene parameter");
            }
            return value;
        }
    }
    std::string SceneProgram::Module(const SceneObjects& source)
    {
        std::string _name;
        const auto _read = [&](std::string_view type)
        {
            if (!type.starts_with("Script "))
            {
                return;
            }
            const auto _id = type.substr(7);
            if (!_name.empty() || _id.empty() ||
                _id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") !=
                    std::string_view::npos)
            {
                throw std::runtime_error("Expected a single scene script identifier");
            }
            _name = _id;
        };
        for (const auto& _object : source.Read())
        {
            _read(_object.component.View());
            for (const auto& _type : _object.Additional())
            {
                _read(_type.View());
            }
        }
        return _name;
    }
    SceneProgram::SceneProgram(const SceneObjects& source, const std::filesystem::path& library)
        : m_name(Module(source))
    {
        if (!Empty())
        {
            m_assembly = Script::Assembly::Load(library / (m_name + ".fassembly"));
        }
    }
    bool SceneProgram::Matches(const SceneObjects& source) const
    {
        return Module(source) == m_name;
    }
    sf4 SceneProgram::Value(std::string_view name, sf4 fallback, sf4 input) const
    {
        const auto* _fn = m_assembly.Lookup(name);
        return _fn ? Checked(Script::Execute(*_fn, input)) : fallback;
    }
    ui4 SceneProgram::Count(std::string_view name, ui4 fallback, ui4 maximum) const
    {
        const auto _v = Value(name, static_cast<sf4>(fallback));
        if (_v < 0 || _v > maximum || _v != std::floor(_v))
        {
            throw std::runtime_error("Invalid count: " + std::string(name));
        }
        return static_cast<ui4>(_v);
    }
    SceneProgram::Curve SceneProgram::Bind(std::string_view name, sf4 fallback) const
    {
        auto _callback = BindContext(name);
        if (!_callback)
        {
            return [fallback](sf4) { return fallback; };
        }
        return [_callback = std::move(_callback)](sf4 x) { return _callback(x, {}); };
    }

    SceneProgram::Callback SceneProgram::BindContext(std::string_view name) const
    {
        const auto* _fn = m_assembly.Lookup(name);
        if (!_fn)
        {
            return {};
        }
#ifdef FLINT_SCRIPT_JIT
        if (_fn->Native())
        {
            return [_code = *_fn](sf4 x, Script::Context context) { return Checked(Script::Execute(_code, x, context)); };
        }
        try
        {
            return [_code = Script::JitFunction(*_fn)](sf4 x, Script::Context context)
            { return Checked(_code(x, context)); };
        }
        catch (const std::runtime_error&)
        {
            // Oversized expressions can still execute in the interpreter.
        }
#endif
        return [_code = *_fn](sf4 x, Script::Context context) { return Checked(Script::Execute(_code, x, context)); };
    }
}
