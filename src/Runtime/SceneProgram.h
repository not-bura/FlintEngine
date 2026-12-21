#pragma once
#include "SceneObjects.h"
#include "Script/Assembly.h"
#include <functional>

namespace FlintEngine::Runtime
{
    class SceneProgram
    {
    public:
        using Callback = std::function<sf4(sf4, Script::Context)>;
        Callback BindContext(std::string_view name) const;
        auto Bindings() const
        {
            return m_assembly.Bindings();
        }
        bool UsesNames() const
        {
            const auto* _fn = m_assembly.Lookup("UpdateEntity");
            return _fn && _fn->Required().named;
        }
        using Curve = std::function<sf4(sf4)>;
        explicit SceneProgram(Script::Assembly assembly, std::string name = "Game")
            : m_name(std::move(name))
            , m_assembly(std::move(assembly))
        {
        }
        SceneProgram() = default;
        static std::string Module(const SceneObjects& source);
        SceneProgram(const SceneObjects& source, const std::filesystem::path& library);
        bool Matches(const SceneObjects& source) const;
        sf4 Value(std::string_view name, sf4 fallback = 0, sf4 input = 0) const;
        ui4 Count(std::string_view name, ui4 fallback, ui4 maximum) const;
        Curve Bind(std::string_view name, sf4 fallback = 0) const;
        const std::string& Name() const
        {
            return m_name;
        }
        bool Empty() const
        {
            return m_name.empty();
        }

    private:
        std::string m_name;
        Script::Assembly m_assembly;
    };
}
