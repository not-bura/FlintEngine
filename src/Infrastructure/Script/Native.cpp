#include "Infrastructure/Script/NativeAPI.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Domain/Script/Assembly.h"
#include <fstream>
#include <stdexcept>

namespace FlintEngine::Script
{
    class NativeEmitter
    {
    public:
        explicit NativeEmitter(FlintStd::ostream& output)
            : m_output(output)
        {
        }

        void Write(const Assembly& assembly, bool scene)
        {
            m_scene = scene;
            if (scene)
            {
                WriteScene(assembly);
                return;
            }
            m_output << "#include <bit>\n#include <cmath>\n";
            // NOTE: Standalone exports compile without engine headers.
            m_output << "namespace FlintStd { using std::bit_cast; using std::cos; using std::fmod; using std::sin; }\n";
            m_output << R"cpp(
#ifdef _WIN32
#define FLINT_EXPORT __declspec(dllexport)
#else
#define FLINT_EXPORT
#endif
#ifdef __AVX2__
#include <immintrin.h>
struct Wide
{
    __m256 lanes;
    Wide(float x) : lanes(_mm256_set1_ps(x)) {}
    Wide(__m256 x) : lanes(x) {}
    Wide operator + (Wide b) const { return _mm256_add_ps(lanes,b.lanes); }
    Wide operator - (Wide b) const { return _mm256_sub_ps(lanes,b.lanes); }
    Wide operator * (Wide b) const { return _mm256_mul_ps(lanes,b.lanes); }
    Wide operator / (Wide b) const { return _mm256_div_ps(lanes,b.lanes); }
};
#endif
)cpp";
            for (const auto& [_name, _fn] : assembly.m_exports)
            {
                const auto _id = Emit(*_fn, 1);
                m_output << "extern \"C\" FLINT_EXPORT float " << NATIVE_PREFIX << _name << "(float x) { return fn"
                         << _id << "(x); }\n";
                m_output << "extern \"C\" FLINT_EXPORT void " << BATCH_PREFIX << _name
                         << "(float* data, unsigned count) {\nunsigned i=0;\n";
                if (m_wide.at(_fn.get()))
                {
                    m_output << "#ifdef __AVX2__\nfor (; count-i>=8; i+=8) {\n"
                             << "Wide x(_mm256_loadu_ps(data+i));\n_mm256_storeu_ps(data+i,fn" << _id
                             << "(x).lanes);\n}\n#endif\n";
                }
                m_output << "for (; i<count; ++i) data[i] = fn" << _id << "(data[i]);\n}\n";
            }
        }

    private:
        bool m_scene = false;
        FlintStd::ostream& m_output;

        void WriteScene(const Assembly& assembly)
        {
            m_output << "#include \"Domain/Script/Assembly.h\"\n#include \"Domain/Std/Core.h\"\n#include \"Domain/Std/Math.h\"\n"
                     << "#include \"Domain/Std/Errors.h\"\n#include \"Domain/Std/Memory.h\"\n#include \"Domain/Std/Text.h\"\n"
                        "namespace FlintEngine::Script {\n";
            for (const auto& [name, function] : assembly.m_exports)
            {
                Emit(*function, 1);
            }
            m_output << "Assembly Assembly::FromAOT() {\nAssembly _assembly;\n";
            for (const auto& binding : assembly.m_bindings)
            {
                m_output << "_assembly.m_bindings.push_back({ \"" << binding.type << "\", \"" << binding.key << "\" });\n";
            }
            for (const auto& [name, function] : assembly.m_exports)
            {
                const auto& _size = function->Required();
                m_output << "{ auto fn = FlintStd::shared_ptr<Function>(new Function());\n"
                         << "fn->m_required = { " << _size.inputs << ", " << _size.outputs << ", " << _size.keys
                         << ", " << (_size.named ? "true" : "false") << " };\n"
                         << "fn->m_native = fn" << m_ids.at(function.get()) << ";\n"
                         << "_assembly.m_exports.emplace(\"" << name << "\", fn); }\n";
            }
            m_output << "return _assembly;\n}\n}\n";
        }

        void EmitContextInstruction(const Function& fn, const Instruction& instruction, const FlintEngine::UTF8String& assign,
                       const FlintEngine::UTF8String& a, const FlintEngine::UTF8String& b)
        {
            if (!m_scene)
            {
                throw FlintStd::runtime_error("Context functions require the scene runtime");
            }
            switch (instruction.code)
            {
            case Operator::LoadInput:
                m_output << assign << "ctx.inputs[" << instruction.data << "]";
                break;
            case Operator::StoreOutput:
                m_output << "if (!FlintStd::isfinite(" << a << ")) throw FlintStd::runtime_error(\"Invalid script output\"); "
                         << "ctx.outputs[" << instruction.data << "] = " << a;
                break;
            case Operator::LoadKey:
                m_output << assign << "ctx.keys[" << instruction.data << "] != 0";
                break;
            case Operator::Read:
            case Operator::Write:
            case Operator::Held:
                m_output << assign << "ctx.Apply(static_cast<Operator>(" << static_cast<ui4>(instruction.code)
                         << "), " << a << ", " << b << ")";
                break;
            default:
            {
                // NOTE: Named operands can contain arbitrary bytes, including quotes and NUL.
                constexpr char HEX[] = "0123456789abcdef";
                const auto& _name = fn.m_names.at(instruction.data);
                m_output << assign << "ctx.Named(static_cast<Operator>(" << static_cast<ui4>(instruction.code)
                         << "), FlintEngine::UTF8StringView(\"";
                for (::size i = 0; i < _name.ByteLength(); ++i)
                {
                    const auto _byte = _name.ByteAt(i);
                    m_output << "\\x" << HEX[_byte >> 4] << HEX[_byte & 15];
                }
                m_output << "\", " << _name.size() << "), " << a << ")";
                break;
            }
            }
        }
        FlintStd::map<const Function*, size> m_ids;
        FlintStd::map<const Function*, bool> m_wide;
        size Emit(const Function& fn, size depth)
        {
            if (depth > 64)
            {
                throw FlintStd::runtime_error("Native call graph exceeds 64 levels");
            }
            if (auto _it = m_ids.find(&fn); _it != m_ids.end())
            {
                return _it->second;
            }
            for (const auto& _call : fn.m_calls)
            {
                Emit(*_call, depth + 1);
            }
            const auto _id = m_ids.size();
            m_ids.emplace(&fn, _id);
            bool _wide = !m_scene;
            for (const auto& _i : fn.m_body)
            {
                if (_i.code > Operator::Div && _i.code != Operator::Return &&
                    !(_i.code == Operator::Call && m_wide.at(fn.m_calls[_i.data].get())))
                {
                    _wide = false;
                    break;
                }
            }
            m_wide.emplace(&fn, _wide);
            if (_wide)
            {
                m_output << "template<class T> ";
            }
            const auto _type = _wide ? "T" : "float";
            m_output << "static inline " << _type << " fn" << _id << "(" << _type << " r0";
            if (m_scene)
            {
                m_output << ", const Context& ctx, ui4& budget, ui4 depth) {\n"
                            "if (depth > 64) throw FlintStd::runtime_error(\"FlintScript call depth exceeded\");\n";
            }
            else
            {
                m_output << ") {\n";
            }
            ui4 _max = 0;
            for (const auto& _i : fn.m_body)
            {
                for (auto _r : { _i.dst, _i.a, _i.b })
                {
                    if (_r > _max)
                    {
                        _max = _r;
                    }
                }
            }
            for (ui4 i = 1; i <= _max; ++i)
            {
                m_output << _type << " r" << i << " = 0;\n";
            }
            size _pc = 0;
            for (const auto& _i : fn.m_body)
            {
                const auto _a = "r" + FlintStd::to_string(_i.a);
                const auto _b = "r" + FlintStd::to_string(_i.b);
                const auto _assign = "r" + FlintStd::to_string(_i.dst) + " = ";
                m_output << "L" << _pc++ << ": ";
                if (m_scene)
                {
                    m_output << "if (!budget) throw FlintStd::runtime_error(\"FlintScript instruction limit exceeded\"); --budget; ";
                }
                switch (_i.code)
                {
                case Operator::Literal:
                    m_output << _assign << "FlintStd::bit_cast<float>(" << _i.data << "u)";
                    break;
                case Operator::Copy:
                    m_output << _assign << _a;
                    break;
                case Operator::Add:
                    m_output << _assign << _a << " + " << _b;
                    break;
                case Operator::Sub:
                    m_output << _assign << _a << " - " << _b;
                    break;
                case Operator::Mul:
                    m_output << _assign << _a << " * " << _b;
                    break;
                case Operator::Div:
                    m_output << _assign << _a << " / " << _b;
                    break;
                case Operator::Neg:
                    m_output << _assign << "-" << _a;
                    break;
                case Operator::LoadInput:
                case Operator::StoreOutput:
                case Operator::LoadKey:
                case Operator::Property:
                case Operator::SetProperty:
                case Operator::Has:
                case Operator::Entity:
                case Operator::Read:
                case Operator::Write:
                case Operator::Held:
                    EmitContextInstruction(fn, _i, _assign, _a, _b);
                    break;
                case Operator::Mod:
                    m_output << _assign << "FlintStd::fmod(" << _a << ", " << _b << ")";
                    break;
                case Operator::Sin:
                    m_output << _assign << "FlintStd::sin(" << _a << ")";
                    break;
                case Operator::Cos:
                    m_output << _assign << "FlintStd::cos(" << _a << ")";
                    break;
                case Operator::Equal:
                    m_output << _assign << _a << " == " << _b;
                    break;
                case Operator::Less:
                    m_output << _assign << _a << " < " << _b;
                    break;
                case Operator::Call:
                    m_output << _assign << "fn" << m_ids.at(fn.m_calls[_i.data].get()) << "(" << _a
                             << (m_scene ? ", ctx, budget, depth + 1)" : ")");
                    break;
                case Operator::Jump:
                    m_output << "goto L" << _i.data;
                    break;
                case Operator::Branch:
                    m_output << "if (!" << _a << ") goto L" << _i.data;
                    break;
                case Operator::BranchLessFalse:
                    m_output << "if (!(" << _a << " < " << _b << ")) goto L" << _i.data;
                    break;
                case Operator::Return:
                    m_output << "return " << _a;
                    break;
                }
                m_output << ";\n";
            }
            m_output << "}\n";
            return _id;
        }
    };

    void EmitNative(const Assembly& assembly, const Path& path, bool scene)
    {
        if (path.Native().extension() != ".cpp")
        {
            throw FlintStd::runtime_error("Expected .cpp output");
        }
        FlintStd::ofstream _file(path.Native());
        _file.exceptions(FlintStd::ios::badbit | FlintStd::ios::failbit);
        NativeEmitter(_file).Write(assembly, scene);
        _file.close();
    }
}
