#pragma once
#include "Domain/Type.h"
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace FlintEngine::Script
{
    inline constexpr ui4 InstructionLimit = 10000000;
    inline constexpr size MaxBytes = 1024 * 1024;
    inline constexpr char Header[] = "FASM\x02";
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
        Return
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
        friend class JitCompiler;
        friend sf4 Execute(const Function&, sf4);
        static sf4 Invoke(const Function& code, sf4 argument, ui4& budget, ui4 depth);
        Function() = default;

    public:
        Function(const Function&) = default;
        Function& operator=(const Function&) = default;

    private:
        std::vector<Instruction> m_body;
        std::vector<std::shared_ptr<const Function>> m_calls;
    };
    class Assembly
    {
    public:
        static Assembly Load(const std::filesystem::path& path);
        const Function& Find(std::string_view name) const;

    private:
        friend class Loader;
        friend class NativeEmitter;
        std::map<std::string, std::shared_ptr<const Function>, std::less<>> m_exports;
    };
    void EmitNative(const Assembly& assembly, const std::filesystem::path& path);
    sf4 Execute(const Function& code, sf4 argument);
}
