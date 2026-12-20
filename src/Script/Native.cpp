#include "Assembly.h"
#include <fstream>
#include <stdexcept>

namespace FlintEngine::Script
{
    class NativeEmitter
    {
    public:
        explicit NativeEmitter(std::ostream& output)
            : m_output(output)
        {
        }

        void Write(const Assembly& assembly)
        {
            m_output << "#include <bit>\n#include <cmath>\n";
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
    Wide operator+(Wide b) const { return _mm256_add_ps(lanes,b.lanes); }
    Wide operator-(Wide b) const { return _mm256_sub_ps(lanes,b.lanes); }
    Wide operator*(Wide b) const { return _mm256_mul_ps(lanes,b.lanes); }
    Wide operator/(Wide b) const { return _mm256_div_ps(lanes,b.lanes); }
};
#endif
)cpp";
            for (const auto& [_name, _fn] : assembly.m_exports)
            {
                const auto _id = Emit(*_fn, 1);
                m_output << "extern \"C\" FLINT_EXPORT float " << NativePrefix << _name << "(float x) { return fn"
                         << _id << "(x); }\n";
                m_output << "extern \"C\" FLINT_EXPORT void " << BatchPrefix << _name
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
        std::ostream& m_output;
        std::map<const Function*, size> m_ids;
        std::map<const Function*, bool> m_wide;
        size Emit(const Function& fn, size depth)
        {
            if (depth > 64)
            {
                throw std::runtime_error("Native call graph exceeds 64 levels");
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
            bool _wide = true;
            for (const auto& _i : fn.m_body)
            {
                if (_i.op > Op::Div && _i.op != Op::Return &&
                    !(_i.op == Op::Call && m_wide.at(fn.m_calls[_i.data].get())))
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
            m_output << "static inline " << _type << " fn" << _id << "(" << _type << " r0) {\n";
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
                const auto _a = "r" + std::to_string(_i.a);
                const auto _b = "r" + std::to_string(_i.b);
                const auto _assign = "r" + std::to_string(_i.dst) + " = ";
                m_output << "L" << _pc++ << ": ";
                switch (_i.op)
                {
                case Op::Literal:
                    m_output << _assign << "std::bit_cast<float>(" << _i.data << "u)";
                    break;
                case Op::Copy:
                    m_output << _assign << _a;
                    break;
                case Op::Add:
                    m_output << _assign << _a << " + " << _b;
                    break;
                case Op::Sub:
                    m_output << _assign << _a << " - " << _b;
                    break;
                case Op::Mul:
                    m_output << _assign << _a << " * " << _b;
                    break;
                case Op::Div:
                    m_output << _assign << _a << " / " << _b;
                    break;
                case Op::Neg:
                    m_output << _assign << "-" << _a;
                    break;
                case Op::LoadInput:
                case Op::StoreOutput:
                case Op::LoadKey:
                case Op::Property:
                case Op::SetProperty:
                case Op::Has:
                case Op::Entity:
                case Op::Read:
                case Op::Write:
                case Op::Held:
                    throw std::runtime_error("Context functions require the scene runtime");
                case Op::Mod:
                    m_output << _assign << "std::fmod(" << _a << ", " << _b << ")";
                    break;
                case Op::Sin:
                    m_output << _assign << "std::sin(" << _a << ")";
                    break;
                case Op::Cos:
                    m_output << _assign << "std::cos(" << _a << ")";
                    break;
                case Op::Equal:
                    m_output << _assign << _a << " == " << _b;
                    break;
                case Op::Less:
                    m_output << _assign << _a << " < " << _b;
                    break;
                case Op::Call:
                    m_output << _assign << "fn" << m_ids.at(fn.m_calls[_i.data].get()) << "(" << _a << ")";
                    break;
                case Op::Jump:
                    m_output << "goto L" << _i.data;
                    break;
                case Op::Branch:
                    m_output << "if (!" << _a << ") goto L" << _i.data;
                    break;
                case Op::BranchLessFalse:
                    m_output << "if (!(" << _a << " < " << _b << ")) goto L" << _i.data;
                    break;
                case Op::Return:
                    m_output << "return " << _a;
                    break;
                }
                m_output << ";\n";
            }
            m_output << "}\n";
            return _id;
        }
    };

    void EmitNative(const Assembly& assembly, const std::filesystem::path& path)
    {
        if (path.extension() != ".cpp")
        {
            throw std::runtime_error("Expected .cpp output");
        }
        std::ofstream _file(path);
        _file.exceptions(std::ios::badbit | std::ios::failbit);
        NativeEmitter(_file).Write(assembly);
        _file.close();
    }
}
