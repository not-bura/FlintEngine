#pragma once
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
        std::span<const sf4> inputs{};
        std::span<sf4> outputs{};
        std::span<const ui1> keys{};
        std::string_view entity{};
        std::span<const std::string_view> components{};
        struct Field
        {
            std::string_view type, key;
            sf4 value;
        };
        std::span<Field> fields{};
        sf4 Named(Op op, std::string_view name, sf4 value) const;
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
        std::vector<Instruction> m_body;
        std::vector<std::string> m_names;
        std::vector<std::shared_ptr<const Function>> m_calls;
    };
    inline constexpr ui4 EntityInputs = 21;
    inline constexpr ui4 EntityOutputs = 9;
    inline constexpr ui4 MaxBindings = 256 - EntityInputs;
    struct ComponentBinding
    {
        std::string type, key;
    };
    class Assembly
    {
    public:
        static void Package(const std::filesystem::path& path, const std::filesystem::path& destination);
        // NOTE: Defined by the generated scene translation unit linked into the Player.
        static Assembly AotGame();
        static Assembly FromBytes(std::string bytes);
        static Assembly Load(const std::filesystem::path& path);
        const Function* Lookup(std::string_view name) const;
        const Function& Find(std::string_view name) const;
        std::span<const ComponentBinding> Bindings() const
        {
            return m_bindings;
        }

    private:
        friend class Loader;
        friend class NativeEmitter;
        std::vector<ComponentBinding> m_bindings;
        std::map<std::string, std::shared_ptr<const Function>, std::less<>> m_exports;
    };
    void EmitNative(const Assembly& assembly, const std::filesystem::path& path, bool scene = false);
    sf4 Execute(const Function& code, sf4 argument, Context context = {});
}
