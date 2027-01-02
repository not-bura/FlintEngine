#pragma once
#include "Domain/IO/Path.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Domain/Type.h"
#include "Domain/Version.h"
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace FlintEngine::Script
{
    inline constexpr ui4 INSTRUCTION_LIMIT  = 10000000;
    inline constexpr size MAX_BYTES         = 1024 * 1024;

    enum class Operator : ui1
    {
        Literal,
        Copy,
        Add,
        Sub,
        Mul,
        Div,
        Neg,
        Sin,
        Cos,
        Less,
        Equal,
        Branch,
        Jump,
        Call,
        BranchLessFalse,
        Return,
        Read,
        Write,
        Held,
        Mod,
        Has,
        Entity,
        Property,
        SetProperty,
        LoadInput,
        StoreOutput,
        LoadKey,
    };

    struct Context
    {
    public:
        Span<const sf4> inputs{ nullptr, 0 };
        Span<sf4> outputs{ nullptr, 0 };
        Span<const ui1> keys{ nullptr, 0 };
        UTF8StringView entity = "";
        Span<const UTF8StringView> components{ nullptr, 0 };

        struct Field
        {
        public:
            UTF8StringView type, key;
            sf4 value;
        };

        Span<Field> fields{ nullptr, 0 };
        sf4 Named(Operator code, UTF8StringView name, sf4 value) const;
        sf4 Apply(Operator code, sf4 index, sf4 value) const;
    };

    struct ContextSize
    {
    public:
        ui4 inputs  = 0;
        ui4 outputs = 0;
        ui4 keys    = 0;
        bool named = false;
        void Check(const Context& context) const;
        void Include(const ContextSize& other);
    };

    struct Instruction
    {
    public:
        Operator code;
        ui1 dst = 0;
        ui1 a = 0;
        ui1 b = 0;
        ui4 data = 0;
    };

    static_assert(sizeof(Instruction) == 8);

    class Function
    {
    public:
        friend class Loader;
        friend class NativeEmitter;
        friend class Assembly;
        friend class JITCompiler;
        friend sf4 Execute(const Function&, sf4, Context);
        static sf4 Invoke(const Function& code, sf4 argument, ui4& budget, ui4 depth, Context context);
        Function() = default;

    public:
        bool Native() const noexcept
        {
            return m_native != nullptr;
        }
        const ContextSize& Required() const
        {
            return m_required;
        }

        Function(const Function&) = default;
        Function& operator = (const Function&) = default;

    private:
        sf4 (*m_native)(sf4, const Context&, ui4&, ui4) = nullptr;
        ContextSize m_required;
        FlintEngine::List<Instruction> m_body;
        FlintEngine::List<UTF8String> m_names;
        FlintEngine::List<FlintStd::shared_ptr<const Function>> m_calls;
    };

    inline constexpr ui4 ENTITY_INPUTS = 21;
    inline constexpr ui4 ENTITY_OUTPUTS = 9;
    inline constexpr ui4 MAX_BINDINGS = 256 - ENTITY_INPUTS;

    struct ComponentBinding
    {
    public:
        UTF8String type;
        UTF8String key;
    };

    class Assembly
    {
    public:
        static void Package(const Path& path, const Path& destination);
        // NOTE: Defined by the generated scene translation unit linked into the Player.
        static Assembly FromAOT();
        static Assembly FromBytes(UTF8String bytes);
        static Assembly Load(const Path& path);
        const Function* Lookup(UTF8StringView name) const;
        const Function& Find(UTF8StringView name) const;

        Span<const ComponentBinding> Bindings() const
        {
            return m_bindings;
        }

    private:
        friend class Loader;
        friend class NativeEmitter;
        FlintEngine::List<ComponentBinding> m_bindings;
        FlintStd::map<UTF8String, FlintStd::shared_ptr<const Function>, FlintStd::less<>> m_exports;
    };

    sf4 Execute(const Function& code, sf4 argument, Context context = {});
}
