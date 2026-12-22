#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Domain/Type.h"
#include "NativeApi.h"
#include <filesystem>
#include <map>
#include <span>
#include <memory>
#include <string>
#include <vector>
namespace FlintEngine::Script
{
    inline constexpr ui4 InstructionLimit = 10000000;
    inline constexpr size MaxBytes = 1024 * 1024;
    enum class Op : ui1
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
        LoadKey
    };
    struct Context
    {
        FlintStd::span<const sf4> inputs{};
        FlintStd::span<sf4> outputs{};
        FlintStd::span<const ui1> keys{};
        FlintStd::string_view entity{};
        FlintStd::span<const FlintStd::string_view> components{};
        struct Field
        {
            FlintStd::string_view type, key;
            sf4 value;
        };
        FlintStd::span<Field> fields{};
        sf4 Named(Op op, FlintStd::string_view name, sf4 value) const;
        sf4 Apply(Op op, sf4 index, sf4 value) const;
    };
    struct ContextSize
    {
        ui4 inputs{}, outputs{}, keys{};
        bool named{};
        void Check(const Context& context) const;
        void Include(const ContextSize& other);
    };
    struct Instruction
    {
        Op op;
        ui1 dst{}, a{}, b{};
        ui4 data{};
    };
    static_assert(sizeof(Instruction) == 8);
    class Function
    {
        friend class Loader;
        friend class NativeEmitter;
        friend class Assembly;
        friend class JitCompiler;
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
        Function& operator=(const Function&) = default;

    private:
        sf4 (*m_native)(sf4, const Context&, ui4&, ui4) = nullptr;
        ContextSize m_required;
        FlintEngine::List<Instruction> m_body;
        FlintEngine::List<FlintStd::string> m_names;
        FlintEngine::List<FlintStd::shared_ptr<const Function>> m_calls;
    };
    inline constexpr ui4 EntityInputs = 21;
    inline constexpr ui4 EntityOutputs = 9;
    inline constexpr ui4 MaxBindings = 256 - EntityInputs;
    struct ComponentBinding
    {
        FlintStd::string type, key;
    };
    class Assembly
    {
    public:
        static void Package(const FlintStd::filesystem::path& path, const FlintStd::filesystem::path& destination);
        // NOTE: Defined by the generated scene translation unit linked into the Player.
        static Assembly AotGame();
        static Assembly FromBytes(FlintStd::string bytes);
        static Assembly Load(const FlintStd::filesystem::path& path);
        const Function* Lookup(FlintStd::string_view name) const;
        const Function& Find(FlintStd::string_view name) const;
        FlintStd::span<const ComponentBinding> Bindings() const
        {
            return m_bindings;
        }

    private:
        friend class Loader;
        friend class NativeEmitter;
        FlintEngine::List<ComponentBinding> m_bindings;
        FlintStd::map<FlintStd::string, FlintStd::shared_ptr<const Function>, FlintStd::less<>> m_exports;
    };
    void EmitNative(const Assembly& assembly, const FlintStd::filesystem::path& path, bool scene = false);
    sf4 Execute(const Function& code, sf4 argument, Context context = {});
}
