#pragma once
#include "Domain/IO/Path.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Application/Scene/SceneObjects.h"
#include "Domain/Script/Assembly.h"
#include <functional>

namespace FlintEngine::Runtime
{
    class SceneProgram
    {
    public:
        using Callback = FlintStd::function<sf4(sf4, Script::Context)>;
        Callback BindContext(UTF8StringView name) const;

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
        explicit SceneProgram(Script::Assembly assembly, UTF8String name = "Main")
            : m_name(FlintStd::move(name))
            , m_assembly(FlintStd::move(assembly))
        {
        }

        SceneProgram() = default;
        static UTF8String Module(const SceneObjects& source);
        SceneProgram(const SceneObjects& source, const Path& library);
        bool Matches(const SceneObjects& source) const;
        sf4 Value(UTF8StringView name, sf4 fallback = 0, sf4 input = 0) const;
        ui4 Count(UTF8StringView name, ui4 fallback, ui4 maximum) const;
        Curve Bind(UTF8StringView name, sf4 fallback = 0) const;
        const UTF8String& Name() const
        {
            return m_name;
        }
        bool Empty() const
        {
            return m_name.empty();
        }

    private:
        UTF8String m_name;
        Script::Assembly m_assembly;
    };
}
