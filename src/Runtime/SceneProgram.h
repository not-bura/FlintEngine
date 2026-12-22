#pragma once
#include "Domain/Std/Core.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "SceneObjects.h"
#include "Script/Assembly.h"
#include <functional>

namespace FlintEngine::Runtime
{
    class SceneProgram
    {
    public:
        using Callback = FlintStd::function<sf4(sf4, Script::Context)>;
        Callback BindContext(FlintStd::string_view name) const;
        auto Bindings() const
        {
            return m_assembly.Bindings();
        }
        bool UsesNames() const
        {
            const auto* _fn = m_assembly.Lookup("UpdateEntity");
            return _fn && _fn->Required().named;
        }
        using Curve = FlintStd::function<sf4(sf4)>;
        explicit SceneProgram(Script::Assembly assembly, FlintStd::string name = "Game")
            : m_name(FlintStd::move(name))
            , m_assembly(FlintStd::move(assembly))
        {
        }
        SceneProgram() = default;
        static FlintStd::string Module(const SceneObjects& source);
        SceneProgram(const SceneObjects& source, const FlintStd::filesystem::path& library);
        bool Matches(const SceneObjects& source) const;
        sf4 Value(FlintStd::string_view name, sf4 fallback = 0, sf4 input = 0) const;
        ui4 Count(FlintStd::string_view name, ui4 fallback, ui4 maximum) const;
        Curve Bind(FlintStd::string_view name, sf4 fallback = 0) const;
        const FlintStd::string& Name() const
        {
            return m_name;
        }
        bool Empty() const
        {
            return m_name.empty();
        }

    private:
        FlintStd::string m_name;
        Script::Assembly m_assembly;
    };
}
